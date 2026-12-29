// Fill out your copyright notice in the Description page of Project Settings.


#include "ChapterControlWorldSubsystem.h"

#include "Kismet/GameplayStatics.h"

#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "STTSSessionLog.h"

void UChapterControlWorldSubsystem::SetChapterData(UDA_ChapterData* inData)
{
	ChapterData = inData;
	if (ChapterData)
	{
		const FString Chapter = ChapterData->ChapterName.IsNone() ? ChapterData->GetName() : ChapterData->ChapterName.ToString();
		STTSSessionLog::SetGameState(TEXT("Chapter"), Chapter);
		STTSSessionLog::Write(TEXT("Chapter"), FString::Printf(TEXT("Chapter set to %s"), *Chapter));
	}
}

namespace
{
	ULevelStreaming* FindLevelToLoad(const UObject* Context, FName LevelName)
	{
		const FString Name = LevelName.ToString();
		ULevelStreaming* Level = UGameplayStatics::GetStreamingLevel(Context, LevelName);
		if (Level == nullptr)
		{
			STTSSessionLog::Write(TEXT("Error"), FString::Printf(TEXT("Streaming level %s not found"), *Name));
			return nullptr;
		}

		STTSSessionLog::SetGameState(TEXT("Level"), Name);
		STTSSessionLog::Write(TEXT("Load"), FString::Printf(TEXT("Loading level %s"), *Name));
		return Level;
	}
}

bool UChapterControlWorldSubsystem::LoadLevel(int index, FName LevelName = NAME_None)
{
	if (ChapterData == nullptr)
		return false;
	
	if (LevelName != NAME_None && ChapterData->LevelNameArray.FindByKey(LevelName))
	{
		ULevelStreaming* Level = FindLevelToLoad(this, LevelName);
		if (Level == nullptr) {return false;}

		Level->SetShouldBeLoaded(true);
		Level->SetShouldBeVisible(true);
		Level->OnLevelLoaded.AddDynamic(this, &UChapterControlWorldSubsystem::CallLevelLoaded);
		lastUsedLevelIndex = index;
		return true;
	}
	
	else if (ChapterData->LevelNameArray.IsValidIndex(index))
	{
		ULevelStreaming* Level = FindLevelToLoad(this, ChapterData->LevelNameArray[index]);
		if (Level == nullptr) {return false;}

		Level->SetShouldBeLoaded(true);
		Level->SetShouldBeVisible(true);
		Level->OnLevelLoaded.AddDynamic(this, &UChapterControlWorldSubsystem::CallLevelLoaded);
		lastUsedLevelIndex = index;
		return true;
	}else
	{
		return false;
	}
}

bool UChapterControlWorldSubsystem::UnloadLevel(int index)
{
	
	if (ChapterData == nullptr)
	{
		return false;
	}

	if (ChapterData->LevelNameArray.IsValidIndex(index))
	{
		ULevelStreaming* Level = UGameplayStatics::GetStreamingLevel(this,ChapterData->LevelNameArray[index]);
		if (Level == nullptr) {return false;}

		STTSSessionLog::Write(TEXT("Load"), FString::Printf(TEXT("Unloading level %s"), *ChapterData->LevelNameArray[index].ToString()));
		Level->SetShouldBeLoaded(false);
		Level->SetShouldBeVisible(false);
		lastUsedLevelIndex = index;
		return true;
	}
	else
	{
		return false;
	}

	
}

void UChapterControlWorldSubsystem::CallLevelLoaded()
{
	OnLevelLoaded.Broadcast();

	GetWorld()->GetStreamingLevels()[lastUsedLevelIndex]->OnLevelLoaded.RemoveAll(this);
}

bool UChapterControlWorldSubsystem::TryGetOnlyVisibleSublevelName(
	FName& OutLevelName) const
{
	OutLevelName = NAME_None;

#if WITH_EDITOR
	const UWorld* EditorWorld = GetWorld();
	
	if (!IsValid(EditorWorld))
		return false;

   // This function is intended to inspect the level-editor world,
    // or than a PIE world - mainly anything that's not a packaged game.
	if (EditorWorld->WorldType != EWorldType::Editor &&
	 EditorWorld->WorldType != EWorldType::PIE)
	{
		return false;
	}
        
    const ULevelStreaming* OnlyVisibleLevel = nullptr;
    for (const ULevelStreaming* StreamingLevel :
         EditorWorld->GetStreamingLevels())
    {
    	//skips if invalid
        if (!IsValid(StreamingLevel))
            continue;
            
        // Only consider ordinary sublevels represented in
        // the editor's Levels collection.
        if (!StreamingLevel->ShowInLevelCollection())
            continue;
    	
        if (!StreamingLevel->GetShouldBeVisibleInEditor())
            continue;

        //stops if a visible level was already found - ensures it only ever finds one in the loop
          if (OnlyVisibleLevel != nullptr)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("More than one visible sublevel: %s and %s"),
                *OnlyVisibleLevel->GetWorldAssetPackageName(),
                *StreamingLevel->GetWorldAssetPackageName()
            );

            return false;
        }

        OnlyVisibleLevel = StreamingLevel;
    }

	//stops if no levels were found
    if (OnlyVisibleLevel == nullptr)
        return false;
        
        FString PackageName =
        OnlyVisibleLevel->GetWorldAssetPackageName();

	
    PackageName = UWorld::RemovePIEPrefix(PackageName);

    OutLevelName = FName(
        *FPackageName::GetShortName(PackageName)
    );

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("Only visible sublevel: %s"),
        *OutLevelName.ToString()
    );

    return true;
#else
    return false;//do nothing if not in editor
#endif
}