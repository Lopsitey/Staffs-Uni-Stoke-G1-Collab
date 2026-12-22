// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu3D/MenuChapterStop.h"

#include "Algo/Count.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DA_ChapterData.h"
#include "Engine/Texture2D.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

AMenuChapterStop::AMenuChapterStop()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Focus"));

	ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ViewCamera"));
	ViewCamera->SetupAttachment(RootComponent);
	ViewCamera->SetRelativeLocation(FVector(-1500.0f, 0.0f, 250.0f));
	ViewCamera->SetAutoActivate(false);

	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(RootComponent);
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetCastShadow(false);

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(RootComponent);
	BeaconLight->SetCastShadows(false);
}

void AMenuChapterStop::BeginPlay()
{
	BeaconLocation = Beacon->GetRelativeLocation();
	BeaconScale = Beacon->GetRelativeScale3D();
	LightIntensity = BeaconLight->Intensity;
	BeaconLight->SetLightColor(AccentColour);

	BeaconMaterial = Beacon->CreateDynamicMaterialInstance(0);
	if (BeaconMaterial)
	{
		BeaconMaterial->SetVectorParameterValue(TEXT("Colour"), AccentColour);
	}

	Super::BeginPlay();
}

void AMenuChapterStop::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FocusAlpha = FMath::FInterpTo(FocusAlpha, bFocused ? 1.0f : 0.0f, DeltaTime, 5.0f);
	const float Glow = IsUnlocked() ? FMath::Lerp(IdleGlow, FocusGlow, FocusAlpha) : LockedGlow;
	const float Time = GetWorld()->GetTimeSeconds();
	const float Bob = FMath::Sin(Time * 1.4f + StopIndex) * BobHeight;

	Beacon->SetRelativeLocation(BeaconLocation + FVector(0.0f, 0.0f, Bob));
	if (const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PlayerController->PlayerCameraManager)
		{
			const FVector ToCamera = PlayerController->PlayerCameraManager->GetCameraLocation() - Beacon->GetComponentLocation();
			const float Sway = FMath::Sin(Time * SwaySpeed + StopIndex) * SwayAngle;
			Beacon->SetWorldRotation(FRotator(0.0f, ToCamera.Rotation().Yaw + Sway, 0.0f));
		}
	}
	Beacon->SetRelativeScale3D(BeaconScale * FMath::Lerp(0.8f, 1.15f, FocusAlpha));
	BeaconLight->SetIntensity(LightIntensity * Glow / FMath::Max(FocusGlow, UE_KINDA_SMALL_NUMBER));

	if (BeaconMaterial)
	{
		BeaconMaterial->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
}

void AMenuChapterStop::SetProgress(TArray<bool> InLevelsUnlocked, bool bInCompleted)
{
	LevelsUnlocked = MoveTemp(InLevelsUnlocked);
	bCompleted = bInCompleted;
	OnProgressChanged();
}

void AMenuChapterStop::SetFocused(bool bInFocused)
{
	if (bFocused != bInFocused)
	{
		bFocused = bInFocused;
		OnFocusChanged(bFocused);
	}
}

int32 AMenuChapterStop::GetLevelsReached() const
{
	return static_cast<int32>(Algo::Count(LevelsUnlocked, true));
}

FText AMenuChapterStop::GetLevelTitle(int32 LevelIndex) const
{
	if (!ChapterData || !ChapterData->LevelNameArray.IsValidIndex(LevelIndex))
	{
		return FText::GetEmpty();
	}

	const FName LevelName = ChapterData->LevelNameArray[LevelIndex];
	const FText* Title = LevelTitles.Find(LevelName);
	return Title ? *Title : FText::FromName(LevelName);
}

int32 AMenuChapterStop::GetStartLevel() const
{
	const int32 StartLevel = bCompleted ? LevelsUnlocked.Find(true) : LevelsUnlocked.FindLast(true);
	return FMath::Max(StartLevel, 0);
}

int32 AMenuChapterStop::FindUnlockedLevel(int32 FromLevel, int32 Step) const
{
	for (int32 Level = FromLevel + Step; Step != 0 && LevelsUnlocked.IsValidIndex(Level); Level += Step)
	{
		if (LevelsUnlocked[Level])
		{
			return Level;
		}
	}
	return INDEX_NONE;
}
