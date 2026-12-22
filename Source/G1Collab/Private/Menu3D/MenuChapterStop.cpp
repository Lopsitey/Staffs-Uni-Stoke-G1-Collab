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

	ApproachCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ApproachCamera"));
	ApproachCamera->SetupAttachment(RootComponent);
	ApproachCamera->SetRelativeLocation(FVector(-2200.0f, 0.0f, 280.0f));
	ApproachCamera->SetAutoActivate(false);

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

	TArray<UStaticMeshComponent*> Meshes;
	GetComponents<UStaticMeshComponent>(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		const FString Name = Mesh->GetName();
		if (Name != TEXT("Portal") && Name != TEXT("PortalRim") && Name != TEXT("Door"))
		{
			continue;
		}

		UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0);
		if (!Material)
		{
			continue;
		}

		float Glow = 1.0f;
		FLinearColor RimColour = FLinearColor::White;
		int32 Slot = 0;
		if (Name == TEXT("Door"))
		{
			Material->GetScalarParameterValue(TEXT("Emissive"), Glow);
			Slot = 1;
		}
		else if (Name == TEXT("PortalRim"))
		{
			Material->GetVectorParameterValue(TEXT("Colour"), RimColour);
			Slot = 2;
		}
		else
		{
			Material->GetScalarParameterValue(TEXT("EdgeGlow"), Glow);
		}
		PortalMaterials.Add(Material);
		PortalGlow.Add(Glow);
		PortalMaterialSlots.Add(Slot);
		PortalRimColours.Add(RimColour);
	}

	SetMenuStarted(false);

	Super::BeginPlay();
}

void AMenuChapterStop::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FocusAlpha = FMath::FInterpTo(FocusAlpha, bFocused ? 1.0f : 0.0f, DeltaTime, 5.0f);
	const float Glow = !bMenuStarted ? 0.0f : (IsUnlocked() ? FMath::Lerp(IdleGlow, FocusGlow, FocusAlpha) : LockedGlow);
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
	SetMenuStarted(bMenuStarted);
}

void AMenuChapterStop::SetFocused(bool bInFocused)
{
	if (bFocused != bInFocused)
	{
		bFocused = bInFocused;
		OnFocusChanged(bFocused);
	}
}

bool AMenuChapterStop::HasApproachCamera() const
{
	return bUseApproachCamera && ApproachCamera != nullptr;
}

void AMenuChapterStop::SetMenuStarted(bool bInMenuStarted)
{
	bMenuStarted = bInMenuStarted;
	Beacon->SetVisibility(bMenuStarted);
	Beacon->SetHiddenInGame(!bMenuStarted);
	BeaconLight->SetVisibility(bMenuStarted);

	const bool bLit = IsUnlocked();
	for (int32 Index = 0; Index < PortalMaterials.Num(); ++Index)
	{
		if (PortalMaterials[Index])
		{
			const int32 Slot = PortalMaterialSlots.IsValidIndex(Index) ? PortalMaterialSlots[Index] : 0;
			if (Slot == 2)
			{
				const FLinearColor Lit = PortalRimColours.IsValidIndex(Index) ? PortalRimColours[Index] : FLinearColor::White;
				PortalMaterials[Index]->SetVectorParameterValue(TEXT("Colour"), bLit ? Lit : Lit * 0.08f);
			}
			else
			{
				PortalMaterials[Index]->SetScalarParameterValue(Slot == 1 ? TEXT("Emissive") : TEXT("EdgeGlow"), bLit ? PortalGlow[Index] : 0.0f);
			}
		}
	}

	TArray<UStaticMeshComponent*> Meshes;
	GetComponents<UStaticMeshComponent>(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		const FString Name = Mesh->GetName();
		if (Name == TEXT("Portal") || Name == TEXT("PortalRim") || Name == TEXT("Door"))
		{
			Mesh->SetVisibility(true);
			Mesh->SetHiddenInGame(false);
		}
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
