#include "STTSSessionLog.h"

#include "Containers/StringConv.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericPlatformCrashContext.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY(LogSTTS);

namespace
{
	const TCHAR* LogBaseName = TEXT("StepsToTheStars-Session");
	constexpr int32 MaxBackupLogs = 5;
	constexpr int32 MaxMessageLength = 512;
	constexpr int64 MaxLogBytes = 512 * 1024;

	struct FSessionLogState
	{
		FCriticalSection Lock;
		bool bRunning = false;
		bool bFull = false;
		bool bCrashCopyStaged = false;
		int64 BytesWritten = 0;
		FString SessionFile;
		FString CrashCopyPath;
		FString LastSettings;

		FDelegateHandle StartupHandle;
		FDelegateHandle PreLoadMapHandle;
		FDelegateHandle PostLoadMapHandle;
		FDelegateHandle LevelAddedHandle;
		FDelegateHandle TravelFailureHandle;
		FDelegateHandle CrashHandle;
		FTSTicker::FDelegateHandle SettingsTicker;
	};

	FSessionLogState& State()
	{
		static FSessionLogState Instance;
		return Instance;
	}

	FString AbsolutePath(const FString& Path)
	{
		return FPaths::ConvertRelativePathToFull(Path);
	}

	FString ShortMapName(const FString& MapName)
	{
		FString Name = UWorld::RemovePIEPrefix(MapName);
		int32 OptionsIndex = INDEX_NONE;
		if (Name.FindChar(TEXT('?'), OptionsIndex))
		{
			Name.LeftInline(OptionsIndex);
		}
		return FPackageName::GetShortName(Name);
	}

	FString CleanMessage(const FString& Message)
	{
		FString Clean = Message.Left(MaxMessageLength);
		Clean.ReplaceCharInline(TEXT('\r'), TEXT(' '));
		Clean.ReplaceCharInline(TEXT('\n'), TEXT(' '));
		return Clean;
	}

	void RotateLogs(const FString& LogDir, const FString& SessionFile)
	{
		IFileManager& Files = IFileManager::Get();
		const FString BackupPrefix = FString(LogBaseName) + TEXT("-backup-");

		if (Files.FileExists(*SessionFile))
		{
			const FString Stamp = Files.GetTimeStamp(*SessionFile).ToString(TEXT("%Y.%m.%d-%H.%M.%S"));
			Files.Move(*FPaths::Combine(LogDir, BackupPrefix + Stamp + TEXT(".log")), *SessionFile, true, true);
		}

		TArray<FString> Backups;
		Files.FindFiles(Backups, *FPaths::Combine(LogDir, BackupPrefix + TEXT("*.log")), true, false);
		Backups.Sort();
		for (int32 Index = 0; Index < Backups.Num() - MaxBackupLogs; ++Index)
		{
			Files.Delete(*FPaths::Combine(LogDir, Backups[Index]));
		}
	}

	void AppendLine(FSessionLogState& Log, const FString& Line)
	{
		// Open and close per line so nothing is buffered when the process crashes.
		FFileHelper::SaveStringToFile(Line, *Log.SessionFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		Log.BytesWritten += FTCHARToUTF8(*Line).Length();
	}

	const TCHAR* SavedLocationKind()
	{
#if PLATFORM_WINDOWS
		const FString SavedDir = AbsolutePath(FPaths::ProjectSavedDir());
		const FString UserDir = AbsolutePath(FPaths::Combine(FPlatformProcess::UserSettingsDir(), FApp::GetProjectName()));
		if (FPaths::IsUnderDirectory(SavedDir, UserDir))
		{
			return TEXT("UserDir");
		}
#endif
		const FString ProjectDir = AbsolutePath(FPaths::ProjectDir());
		return FPaths::IsUnderDirectory(AbsolutePath(FPaths::ProjectSavedDir()), ProjectDir) ? TEXT("ProjectDir") : TEXT("Custom");
	}

	void LogSettingsIfChanged()
	{
		const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		if (!Settings)
		{
			return;
		}

		const FIntPoint Resolution = Settings->GetScreenResolution();
		const TCHAR* WindowMode =
			Settings->GetFullscreenMode() == EWindowMode::Fullscreen ? TEXT("Fullscreen") :
			Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen ? TEXT("Borderless") : TEXT("Windowed");
		const FString Summary = FString::Printf(TEXT("%dx%d %s, quality %d, VSync %s, frame limit %.0f"),
			Resolution.X, Resolution.Y, WindowMode, Settings->GetOverallScalabilityLevel(),
			Settings->IsVSyncEnabled() ? TEXT("on") : TEXT("off"), Settings->GetFrameRateLimit());

		FSessionLogState& Log = State();
		if (Summary != Log.LastSettings)
		{
			Log.LastSettings = Summary;
			STTSSessionLog::Write(TEXT("Settings"), Summary);
		}
	}

	void OnEngineReady()
	{
		FSessionLogState& Log = State();
		if (GEngine)
		{
			Log.TravelFailureHandle = GEngine->OnTravelFailure().AddLambda([](UWorld*, ETravelFailure::Type Failure, const FString&)
			{
				STTSSessionLog::Write(TEXT("Error"), FString::Printf(TEXT("Map travel failed: %s"), ETravelFailure::ToString(Failure)));
			});
		}
		LogSettingsIfChanged();
		Log.SettingsTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			LogSettingsIfChanged();
			return true;
		}), 2.0f);
	}

	void StageCrashCopy()
	{
		// AddFile moves its source into the crash folder, so hand over a copy and keep the original in Logs.
		FSessionLogState& Log = State();
		if (Log.bCrashCopyStaged)
		{
			return;
		}
		Log.bCrashCopyStaged = true;
		IFileManager::Get().Copy(*Log.CrashCopyPath, *Log.SessionFile, true, true, false, nullptr, FILEREAD_AllowWrite, FILEWRITE_AllowRead);
	}
}

void STTSSessionLog::Write(const TCHAR* Category, const FString& Message)
{
	const FString Clean = CleanMessage(Message);
	UE_LOG(LogSTTS, Log, TEXT("[%s] %s"), Category, *Clean);

	FSessionLogState& Log = State();
	FScopeLock Guard(&Log.Lock);
	if (!Log.bRunning || Log.bFull)
	{
		return;
	}

	const FDateTime Now = FDateTime::UtcNow();
	const FString Stamp = FString::Printf(TEXT("[%s:%03d]"), *Now.ToString(TEXT("%Y.%m.%d-%H.%M.%S")), Now.GetMillisecond());
	AppendLine(Log, FString::Printf(TEXT("%s Log%s: %s\n"), *Stamp, Category, *Clean));
	if (Log.BytesWritten >= MaxLogBytes)
	{
		AppendLine(Log, FString::Printf(TEXT("%s LogSession: Session log size limit reached.\n"), *Stamp));
		Log.bFull = true;
	}
}

void STTSSessionLog::SetGameState(const TCHAR* Key, const FString& Value)
{
	if (State().bRunning)
	{
		FGenericCrashContext::SetGameData(FString(TEXT("STTS.")) + Key, Value.Left(128));
	}
}

void STTSSessionLog::Start()
{
	FSessionLogState& Log = State();
	if (Log.bRunning || IsRunningCommandlet())
	{
		return;
	}

	const FString LogDir = AbsolutePath(FPaths::ProjectLogDir());
	Log.SessionFile = FPaths::Combine(LogDir, FString(LogBaseName) + TEXT(".log"));
	Log.CrashCopyPath = FPaths::Combine(LogDir, FString(LogBaseName) + TEXT("-Crash.log"));

	IFileManager& Files = IFileManager::Get();
	Files.MakeDirectory(*LogDir, true);
	Files.Delete(*Log.CrashCopyPath, false, true, true);
	RotateLogs(LogDir, Log.SessionFile);

	Log.bRunning = true;
	Log.bFull = false;
	Log.BytesWritten = 0;
	Log.LastSettings.Reset();

	FString GameVersion;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), GameVersion, GGameIni);

	FGenericCrashContext::AddFile(Log.CrashCopyPath);
	Log.CrashHandle = FCoreDelegates::OnHandleSystemError.AddStatic(&StageCrashCopy);

	SetGameState(TEXT("GameVersion"), GameVersion);
	SetGameState(TEXT("SavedLocation"), SavedLocationKind());
	SetGameState(TEXT("StartTicks"), LexToString(FDateTime::UtcNow().GetTicks()));

	Write(TEXT("Session"), FString::Printf(TEXT("Steps to the Stars %s (%s, %s, UE %s)"),
		*GameVersion, LexToString(FApp::GetBuildConfiguration()), FPlatformMisc::GetEngineMode(),
		*FEngineVersion::Current().ToString(EVersionComponent::Patch)));
	FString OSLabel, OSSubLabel;
	FPlatformMisc::GetOSVersions(OSLabel, OSSubLabel);
	Write(TEXT("System"), FString::Printf(TEXT("%s | %s (%d cores) | %s | %u GB RAM"),
		*(OSLabel + TEXT(" ") + OSSubLabel).TrimStartAndEnd(), *FPlatformMisc::GetCPUBrand().TrimStartAndEnd(), FPlatformMisc::NumberOfCores(),
		*FPlatformMisc::GetPrimaryGPUBrand(), FPlatformMemory::GetConstants().TotalPhysicalGB));

	Log.StartupHandle = FCoreDelegates::OnFEngineLoopInitComplete.AddStatic(&OnEngineReady);
	Log.PreLoadMapHandle = FCoreUObjectDelegates::PreLoadMap.AddLambda([](const FString& MapName)
	{
		const FString Map = ShortMapName(MapName);
		SetGameState(TEXT("Map"), Map);
		SetGameState(TEXT("Chapter"), FString());
		SetGameState(TEXT("Level"), FString());
		Write(TEXT("Load"), FString::Printf(TEXT("Loading map %s"), *Map));
	});
	Log.PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddLambda([](UWorld* World)
	{
		if (!World)
		{
			Write(TEXT("Error"), TEXT("Map failed to load"));
			return;
		}
		Write(TEXT("Load"), FString::Printf(TEXT("Loaded map %s"), *ShortMapName(World->GetMapName())));
		LogSettingsIfChanged();
	});
	Log.LevelAddedHandle = FWorldDelegates::LevelAddedToWorld.AddLambda([](ULevel* Level, UWorld* World)
	{
		if (Level && World && World->IsGameWorld() && !Level->IsPersistentLevel())
		{
			Write(TEXT("Load"), FString::Printf(TEXT("Sublevel %s added"), *ShortMapName(Level->GetOutermost()->GetName())));
		}
	});
}

void STTSSessionLog::Stop()
{
	FSessionLogState& Log = State();
	if (!Log.bRunning)
	{
		return;
	}

	if (!Log.bCrashCopyStaged)
	{
		Write(TEXT("Session"), TEXT("Session ended normally"));
	}

	FTSTicker::RemoveTicker(Log.SettingsTicker);
	FCoreDelegates::OnFEngineLoopInitComplete.Remove(Log.StartupHandle);
	FCoreDelegates::OnHandleSystemError.Remove(Log.CrashHandle);
	FCoreUObjectDelegates::PreLoadMap.Remove(Log.PreLoadMapHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(Log.PostLoadMapHandle);
	FWorldDelegates::LevelAddedToWorld.Remove(Log.LevelAddedHandle);
	if (GEngine)
	{
		GEngine->OnTravelFailure().Remove(Log.TravelFailureHandle);
	}

	FScopeLock Guard(&Log.Lock);
	Log.bRunning = false;
}

void USTTSSessionLogLibrary::LogSessionEvent(FName Category, const FString& Message)
{
	FString Clean;
	for (const TCHAR Char : Category.IsNone() ? FString(TEXT("Game")) : Category.ToString())
	{
		if (FChar::IsAlnum(Char) && Clean.Len() < 32)
		{
			Clean.AppendChar(Char);
		}
	}
	STTSSessionLog::Write(Clean.IsEmpty() ? TEXT("Game") : *Clean, Message);
}
