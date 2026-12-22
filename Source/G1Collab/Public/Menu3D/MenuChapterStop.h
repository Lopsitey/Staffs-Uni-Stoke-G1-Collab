// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MenuChapterStop.generated.h"

class UCameraComponent;
class UDA_ChapterData;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
class UTexture2D;

/**
 * One chapter's spot on the mountain. The actor marks the focus point, ViewCamera frames it.
 */
UCLASS()
class G1COLLAB_API AMenuChapterStop : public AActor
{
	GENERATED_BODY()

public:
	AMenuChapterStop();

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> ViewCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> ApproachCamera; // Optional first framing, used to pan into the cave mouth
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> BeaconLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	int32 StopIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	bool bUseApproachCamera = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	TObjectPtr<UDA_ChapterData> ChapterData;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText ChapterNumber;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> NameTexture; // DisplayName is shown as text when this is empty
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> CardArt;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> Icon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor AccentColour = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TMap<FName, FText> LevelTitles; // Keyed by the names in ChapterData's LevelNameArray

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float IdleGlow = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float FocusGlow = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float LockedGlow = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float BobHeight = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float SwayAngle = 7.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
	float SwaySpeed = 0.35f;

	void SetProgress(TArray<bool> InLevelsUnlocked, bool bInCompleted);
	void SetFocused(bool bInFocused);
	void SetMenuStarted(bool bInMenuStarted);
	bool HasApproachCamera() const;

	UFUNCTION(BlueprintPure, Category = "Chapter")
	bool IsUnlocked() const { return LevelsUnlocked.Contains(true); }
	UFUNCTION(BlueprintPure, Category = "Chapter")
	bool IsCompleted() const { return bCompleted; }
	UFUNCTION(BlueprintPure, Category = "Chapter")
	bool IsLevelUnlocked(int32 LevelIndex) const { return LevelsUnlocked.IsValidIndex(LevelIndex) && LevelsUnlocked[LevelIndex]; }
	UFUNCTION(BlueprintPure, Category = "Chapter")
	int32 GetLevelCount() const { return LevelsUnlocked.Num(); }
	UFUNCTION(BlueprintPure, Category = "Chapter")
	int32 GetLevelsReached() const;
	UFUNCTION(BlueprintPure, Category = "Chapter")
	FText GetLevelTitle(int32 LevelIndex) const;

	int32 GetStartLevel() const; // The furthest level reached, or the first once the chapter is complete
	int32 FindUnlockedLevel(int32 FromLevel, int32 Step) const;

	UFUNCTION(BlueprintImplementableEvent, Category = "Chapter")
	void OnFocusChanged(bool bIsFocused);
	UFUNCTION(BlueprintImplementableEvent, Category = "Chapter")
	void OnProgressChanged();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BeaconMaterial;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PortalMaterials;
	TArray<float> PortalGlow;
	TArray<int32> PortalMaterialSlots; // 1 when the stored glow is the door Emissive parameter, 2 for the rim colour
	TArray<FLinearColor> PortalRimColours;

	TArray<bool> LevelsUnlocked;
	bool bCompleted = false;
	bool bFocused = false;
	bool bMenuStarted = false;
	float FocusAlpha = 0.0f;
	float LightIntensity = 0.0f;
	FVector BeaconLocation = FVector::ZeroVector;
	FVector BeaconScale = FVector::OneVector;
};
