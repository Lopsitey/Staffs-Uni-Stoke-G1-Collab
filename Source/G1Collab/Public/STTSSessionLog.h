#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "STTSSessionLog.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSTTS, Log, All);

/**
 * Writes a short per-session event log to Saved/Logs/StepsToTheStars-Session.log.
 * Unlike UE_LOG, this also works in Shipping builds. The file is attached to crash reports.
 * Everything written here can end up in a public GitHub issue, so never log personal data.
 */
namespace STTSSessionLog
{
	G1COLLAB_API void Start();
	G1COLLAB_API void Stop();
	G1COLLAB_API void Write(const TCHAR* Category, const FString& Message);

	/** Records a value shown in the crash report's game state section. An empty value clears it. */
	G1COLLAB_API void SetGameState(const TCHAR* Key, const FString& Value);
}

UCLASS()
class G1COLLAB_API USTTSSessionLogLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Adds an event to the session log sent with crash reports. Do not include player names, paths or IDs. */
	UFUNCTION(BlueprintCallable, Category = "Steps To The Stars|Session Log")
	static void LogSessionEvent(FName Category, const FString& Message);
};
