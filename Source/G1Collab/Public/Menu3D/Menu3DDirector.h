// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Menu3DDirector.generated.h"

class AMenuChapterStop;
class UCameraComponent;
class UDA_ChapterData;
class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMeshComponent;
class UUserWidget;

UENUM(BlueprintType)
enum class EMenu3DView : uint8
{
	Title,
	Chapter,
	Launching
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMenu3DViewSignature, EMenu3DView, View);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMenu3DStopSignature, AMenuChapterStop*, Stop, int32, LevelIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMenu3DBackSignature);

/**
 * Camera rig and selection logic for the 3D chapter select.
 * Place one with its origin on the mountain's axis: camera moves orbit that axis rather than cutting through the rock.
 */
UCLASS(Abstract)
class G1COLLAB_API AMenu3DDirector : public APawn
{
	GENERATED_BODY()

public:
	AMenu3DDirector();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> TitleView; // Only frames the title shot, never rendered from
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Trail; // Lit up to the furthest unlocked stop, its U coordinate is the stop index

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0.05"))
	float ChapterMoveDuration = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0.05"))
	float TitleMoveDuration = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0.05"))
	float LaunchDuration = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float LaunchPush = 0.55f; // How far towards the stop the camera dives on launch
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float SwayAngle = 0.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float SwayDistance = 22.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float SwaySpeed = 0.22f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float TitleDriftAngle = 7.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "1.0"))
	float TitleDriftPeriod = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<USoundBase> MoveSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<USoundBase> LevelSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<USoundBase> ConfirmSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<USoundBase> DeniedSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<USoundBase> BackSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0.0"))
	float SoundVolume = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> HudClass;

	UPROPERTY(BlueprintAssignable, Category = "Menu3D")
	FMenu3DViewSignature OnViewChanged;
	UPROPERTY(BlueprintAssignable, Category = "Menu3D")
	FMenu3DStopSignature OnSelectionChanged; // Fires for a new stop and for a new start level on the same stop
	UPROPERTY(BlueprintAssignable, Category = "Menu3D")
	FMenu3DStopSignature OnChapterConfirmed;
	UPROPERTY(BlueprintAssignable, Category = "Menu3D")
	FMenu3DStopSignature OnConfirmDenied;
	UPROPERTY(BlueprintAssignable, Category = "Menu3D")
	FMenu3DBackSignature OnBack;

	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Next() { SelectStop(SelectedStop + 1); }
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Previous() { SelectStop(SelectedStop - 1); }
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void SelectStop(int32 NewStop);
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void StepLevel(int32 Step);
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Confirm();
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Back();
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void RefreshProgress(); // Re-reads the save through IsLevelUnlocked

	UFUNCTION(BlueprintPure, Category = "Menu3D")
	EMenu3DView GetView() const { return View; }
	UFUNCTION(BlueprintPure, Category = "Menu3D")
	AMenuChapterStop* GetSelectedStop() const;
	UFUNCTION(BlueprintPure, Category = "Menu3D")
	int32 GetSelectedLevel() const { return SelectedLevel; }
	UFUNCTION(BlueprintPure, Category = "Menu3D")
	const TArray<AMenuChapterStop*>& GetStops() const { return ObjectPtrDecay(Stops); }

	UFUNCTION(BlueprintImplementableEvent, Category = "Menu3D")
	bool IsLevelUnlocked(FName LevelName) const;
	UFUNCTION(BlueprintImplementableEvent, Category = "Menu3D")
	void StartChapter(UDA_ChapterData* ChapterData, int32 LevelIndex); // Called once the launch dive has faded to black

protected:
	virtual void BeginPlay() override;

private:
	struct FPose
	{
		FVector Orbit = FVector::ZeroVector; // Angle, radius and height around the mountain's axis
		FVector Aim = FVector::ZeroVector; // Yaw relative to the orbit angle, pitch, field of view
	};

	FPose MakePose(const FTransform& ViewTransform, float FieldOfView) const;
	void StartMove(FPose Target, float Duration);
	void AdvanceMove(float DeltaTime);
	void UpdateCamera(float DeltaTime);
	void FocusSelectedStop(float Duration);
	void SetView(EMenu3DView NewView);
	void PlayMenuSound(USoundBase* Sound, float Pitch = 1.0f) const;

	UPROPERTY()
	TArray<TObjectPtr<AMenuChapterStop>> Stops;
	UPROPERTY()
	TObjectPtr<UUserWidget> Hud;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TrailMaterial;

	EMenu3DView View = EMenu3DView::Title;
	int32 SelectedStop = 0;
	int32 SelectedLevel = 0;
	bool bChapterStarted = false;

	FPose Pose;
	FPose PoseVelocity;
	FPose MoveStart;
	FPose MoveStartVelocity;
	FPose MoveTarget;
	float MoveTime = 0.0f;
	float MoveDuration = 1.0f;
	float TitleWeight = 1.0f;
	float TrailProgress = -1.0f;
	float TrailTarget = 0.0f;
};
