// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu3D/Menu3DDirector.h"

#include "Algo/Sort.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "DA_ChapterData.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Menu3D/MenuChapterStop.h"
#include "UObject/ConstructorHelpers.h"

AMenu3DDirector::AMenu3DDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("MountainAxis"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);

	TitleView = CreateDefaultSubobject<UCameraComponent>(TEXT("TitleView"));
	TitleView->SetupAttachment(RootComponent);
	TitleView->SetRelativeLocation(FVector(-20000.0f, 0.0f, 5000.0f));
	TitleView->SetAutoActivate(false);

	Trail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trail"));
	Trail->SetupAttachment(RootComponent);
	Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trail->SetCastShadow(false);
	Trail->SetHiddenInGame(true);
	Trail->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BeadMesh(TEXT("/Game/Prototypes/Menu3D/Meshes/SM_Menu3D_Bead.SM_Menu3D_Bead"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BeadMaterial(TEXT("/Game/Prototypes/Menu3D/Materials/M_Menu3D_Beacon.M_Menu3D_Beacon"));
	if (BeadMesh.Succeeded())
	{
		TrailBeadMesh = BeadMesh.Object;
	}
	if (BeadMaterial.Succeeded())
	{
		TrailBeadMaterial = BeadMaterial.Object;
	}
}

void AMenu3DDirector::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Camera->SetWorldTransform(TitleView->GetComponentTransform());
	Camera->SetFieldOfView(TitleView->FieldOfView);
}

void AMenu3DDirector::BeginPlay()
{
	for (TActorIterator<AMenuChapterStop> It(GetWorld()); It; ++It)
	{
		Stops.Add(*It);
	}
	Algo::SortBy(Stops, [](const AMenuChapterStop* Stop) { return Stop->StopIndex; });

	TrailMaterial = Trail->CreateDynamicMaterialInstance(0);
	UpdateSkyBackdrop();
	RefreshProgress();
	SelectedStop = FMath::Max(Stops.FindLastByPredicate([](const AMenuChapterStop* Stop) { return Stop->IsUnlocked(); }), 0);

	Pose = MakePose(TitleView->GetComponentTransform(), TitleView->FieldOfView);
	StartMove(Pose, TitleMoveDuration);

	if (APlayerController* PlayerController = GetController<APlayerController>())
	{
		PlayerController->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
		PlayerController->SetShowMouseCursor(true);
		if (PlayerController->PlayerCameraManager)
		{
			PlayerController->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, TitleMoveDuration, FLinearColor::Black);
		}

		if (HudClass)
		{
			Hud = CreateWidget<UUserWidget>(PlayerController, HudClass);
			Hud->AddToViewport();
		}
	}

	Super::BeginPlay();
}

void AMenu3DDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AdvanceMove(DeltaTime);
	UpdateCamera(DeltaTime);

	const AMenuChapterStop* Stop = GetSelectedStop();
	if (View == EMenu3DView::Launching && !bChapterStarted && MoveTime >= MoveDuration && Stop)
	{
		bChapterStarted = true;
		StartChapter(Stop->ChapterData, SelectedLevel);
	}

	if (bContinuePending && MoveTime >= MoveDuration)
	{
		bContinuePending = false;
		ContinueFocusMove();
	}

	if (bHoldingApproach)
	{
		ApproachHold -= DeltaTime;
		if (ApproachHold <= 0.0f)
		{
			bHoldingApproach = false;
			AMenuChapterStop* CaveStop = GetSelectedStop();
			if (CaveStop)
			{
				bCaveEnterMouth = true;
				StartWorldMove(CaveMouthPose(*CaveStop), CaveStop->ViewCamera->FieldOfView, ChapterMoveDuration * 0.55f);
			}
		}
	}
}

void AMenu3DDirector::SelectStop(int32 NewStop)
{
	if (View != EMenu3DView::Chapter || !Stops.IsValidIndex(NewStop) || NewStop == SelectedStop || bContinuePending || bHoldingApproach)
	{
		return;
	}

	Stops[SelectedStop]->SetFocused(false);
	PlayMenuSound(MoveSound, FMath::FRandRange(0.95f, 1.05f));

	AMenuChapterStop* Leaving = GetSelectedStop();
	if (Leaving && Leaving->HasApproachCamera())
	{
		PendingStop = NewStop;
		bLeavingToTitle = false;
		bEnteringInterior = false;
		bCaveLeaveMouth = true;
		StartWorldMove(CaveMouthPose(*Leaving), Leaving->ApproachCamera->FieldOfView, ChapterMoveDuration * 0.55f);
		UpdatePresentation();
		return;
	}

	SelectedStop = NewStop;
	FocusSelectedStop(ChapterMoveDuration);
}

void AMenu3DDirector::StepLevel(int32 Step)
{
	AMenuChapterStop* Stop = GetSelectedStop();
	if (View != EMenu3DView::Chapter || !Stop)
	{
		return;
	}

	const int32 NewLevel = Stop->FindUnlockedLevel(SelectedLevel, Step);
	if (NewLevel != INDEX_NONE)
	{
		SelectedLevel = NewLevel;
		PlayMenuSound(LevelSound, 1.0f + 0.06f * NewLevel);
		OnSelectionChanged.Broadcast(Stop, SelectedLevel);
	}
}

void AMenu3DDirector::Confirm()
{
	AMenuChapterStop* Stop = GetSelectedStop();
	if (!Stop || View == EMenu3DView::Launching || bHoldingApproach || bContinuePending || bEnteringInterior || bCaveEnterMouth || bCaveLeaveMouth)
	{
		return;
	}

	if (View == EMenu3DView::Title)
	{
		PlayMenuSound(ConfirmSound);
		SetView(EMenu3DView::Chapter);
		FocusSelectedStop(TitleMoveDuration);
		UpdatePresentation();
		return;
	}

	if (!Stop->IsUnlocked())
	{
		PlayMenuSound(DeniedSound);
		OnConfirmDenied.Broadcast(Stop, SelectedLevel);
		return;
	}

	PlayMenuSound(ConfirmSound, 0.78f);
	SetView(EMenu3DView::Launching);

	const FVector Focus = Stop->GetActorLocation();
	const FVector Eye = Stop->ViewCamera->GetComponentLocation();
	const FTransform DiveView((Focus - Eye).Rotation(), FMath::Lerp(Eye, Focus, LaunchPush));
	if (Stop->HasApproachCamera() || bWorldMove)
	{
		StartWorldMove(DiveView, Stop->ViewCamera->FieldOfView, LaunchDuration);
	}
	else
	{
		StartMove(MakePose(DiveView, Stop->ViewCamera->FieldOfView), LaunchDuration);
	}

	const APlayerController* PlayerController = GetController<APlayerController>();
	if (PlayerController && PlayerController->PlayerCameraManager)
	{
		PlayerController->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, LaunchDuration, FLinearColor::Black, false, true);
	}
	OnChapterConfirmed.Broadcast(Stop, SelectedLevel);
}

void AMenu3DDirector::Back()
{
	if (View != EMenu3DView::Chapter || bContinuePending || bHoldingApproach)
	{
		return;
	}

	Stops[SelectedStop]->SetFocused(false);
	PlayMenuSound(BackSound, 0.8f);

	AMenuChapterStop* Leaving = GetSelectedStop();
	if (Leaving && Leaving->HasApproachCamera())
	{
		bLeavingToTitle = true;
		PendingStop = INDEX_NONE;
		bEnteringInterior = false;
		bCaveLeaveMouth = true;
		StartWorldMove(CaveMouthPose(*Leaving), Leaving->ApproachCamera->FieldOfView, ChapterMoveDuration * 0.55f);
		UpdatePresentation();
		OnBack.Broadcast();
		return;
	}

	SetView(EMenu3DView::Title);
	StartMove(MakePose(TitleView->GetComponentTransform(), TitleView->FieldOfView), TitleMoveDuration);
	UpdatePresentation();
	OnBack.Broadcast();
}

void AMenu3DDirector::RefreshProgress()
{
	TrailTarget = 0.0f;
	for (AMenuChapterStop* Stop : Stops)
	{
		TArray<bool> LevelsUnlocked;
		bool bCompleted = false;
		if (const UDA_ChapterData* Chapter = Stop->ChapterData)
		{
			for (const FName LevelName : Chapter->LevelNameArray)
			{
				LevelsUnlocked.Add(IsLevelUnlocked(LevelName));
			}

			// The save only records levels reached, so a chapter is complete once the next one has been entered
			const UDA_ChapterData* NextChapter = Chapter->NextChapter.LoadSynchronous();
			bCompleted = NextChapter && !NextChapter->LevelNameArray.IsEmpty() && IsLevelUnlocked(NextChapter->LevelNameArray[0]);
		}

		Stop->SetProgress(MoveTemp(LevelsUnlocked), bCompleted);
		if (Stop->IsUnlocked())
		{
			TrailTarget = Stop->StopIndex;
		}
	}
	RebuildTrail();
	UpdatePresentation();

	AMenuChapterStop* Stop = GetSelectedStop();
	if (View == EMenu3DView::Chapter && Stop)
	{
		SelectedLevel = Stop->IsLevelUnlocked(SelectedLevel) ? SelectedLevel : Stop->GetStartLevel();
		OnSelectionChanged.Broadcast(Stop, SelectedLevel);
	}
}

AMenuChapterStop* AMenu3DDirector::GetSelectedStop() const
{
	return Stops.IsValidIndex(SelectedStop) ? Stops[SelectedStop] : nullptr;
}

AMenu3DDirector::FPose AMenu3DDirector::MakePose(const FTransform& ViewTransform, float FieldOfView) const
{
	const FVector Offset = ViewTransform.GetLocation() - GetActorLocation();
	const FRotator Rotation = ViewTransform.Rotator();
	const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));

	FPose Result;
	Result.Orbit = FVector(Angle, Offset.Size2D(), Offset.Z);
	Result.Aim = FVector(FRotator::NormalizeAxis(Rotation.Yaw - Angle), Rotation.Pitch, FieldOfView);
	return Result;
}

void AMenu3DDirector::StartMove(FPose Target, float Duration)
{
	// Take the short way round, and carry the current speed over so interrupted moves stay smooth
	bWorldMove = false;
	bHoldWorld = false;
	Target.Orbit.X = Pose.Orbit.X + FMath::FindDeltaAngleDegrees(Pose.Orbit.X, Target.Orbit.X);
	Target.Aim.X = Pose.Aim.X + FMath::FindDeltaAngleDegrees(Pose.Aim.X, Target.Aim.X);
	MoveStart = Pose;
	MoveStartVelocity = PoseVelocity;
	MoveTarget = Target;
	MoveTime = 0.0f;
	MoveDuration = FMath::Max(Duration, UE_KINDA_SMALL_NUMBER);
	bContinuePending = bEnteringInterior;
}

void AMenu3DDirector::StartWorldMove(const FTransform& Target, float FieldOfView, float Duration)
{
	bWorldMove = true;
	WorldStart = Camera->GetComponentTransform();
	WorldTarget = Target;
	WorldFovStart = Camera->FieldOfView;
	WorldFovTarget = FieldOfView;
	MoveTime = 0.0f;
	MoveDuration = FMath::Max(Duration, UE_KINDA_SMALL_NUMBER);
	PoseVelocity = FPose();
	bContinuePending = View != EMenu3DView::Launching;
}

void AMenu3DDirector::AdvanceMove(float DeltaTime)
{
	MoveTime = FMath::Min(MoveTime + DeltaTime, MoveDuration);
	const double Alpha = MoveTime / MoveDuration;

	if (bWorldMove)
	{
		return;
	}

	const auto Ease = [this, Alpha](const FVector& Start, const FVector& StartVelocity, const FVector& End, FVector& OutVelocity)
	{
		const FVector StartTangent = StartVelocity * MoveDuration;
		OutVelocity = FMath::CubicInterpDerivative(Start, StartTangent, End, FVector::ZeroVector, Alpha) / MoveDuration;
		return FMath::CubicInterp(Start, StartTangent, End, FVector::ZeroVector, Alpha);
	};
	Pose.Orbit = Ease(MoveStart.Orbit, MoveStartVelocity.Orbit, MoveTarget.Orbit, PoseVelocity.Orbit);
	Pose.Aim = Ease(MoveStart.Aim, MoveStartVelocity.Aim, MoveTarget.Aim, PoseVelocity.Aim);
}

void AMenu3DDirector::UpdateCamera(float DeltaTime)
{
	const float Time = GetWorld()->GetTimeSeconds();
	const auto Sway = [Noise = Time * SwaySpeed](float Offset) { return FMath::PerlinNoise1D(Noise + Offset); };

	if (bHoldWorld && !bWorldMove)
	{
		Camera->SetWorldTransform(WorldTarget);
		Camera->SetFieldOfView(WorldFovTarget);
		return;
	}

	if (bWorldMove)
	{
		const float Alpha = FMath::InterpEaseInOut(0.0f, 1.0f, MoveTime / MoveDuration, 2.0f);
		const FVector Location = FMath::Lerp(WorldStart.GetLocation(), WorldTarget.GetLocation(), Alpha);
		const FQuat Rotation = FQuat::Slerp(WorldStart.GetRotation(), WorldTarget.GetRotation(), Alpha);
		Camera->SetWorldLocationAndRotation(Location, Rotation);
		Camera->SetFieldOfView(FMath::Lerp(WorldFovStart, WorldFovTarget, Alpha));
		return;
	}

	TitleWeight = FMath::FInterpTo(TitleWeight, View == EMenu3DView::Title ? 1.0f : 0.0f, DeltaTime, 3.0f);
	const double Angle = Pose.Orbit.X + TitleWeight * TitleDriftAngle * FMath::Sin(Time * UE_TWO_PI / TitleDriftPeriod);

	const FRotator Rotation(Pose.Aim.Y + Sway(0.3f) * SwayAngle, Angle + Pose.Aim.X + Sway(17.7f) * SwayAngle, Sway(41.1f) * SwayAngle);
	const FVector Location = GetActorLocation() + FRotator(0.0, Angle, 0.0).RotateVector(FVector(Pose.Orbit.Y, 0.0, Pose.Orbit.Z));
	const FVector SwayOffset(0.0, Sway(63.9f) * SwayDistance, Sway(88.2f) * SwayDistance);

	Camera->SetWorldLocationAndRotation(Location + Rotation.RotateVector(SwayOffset), Rotation);
	Camera->SetFieldOfView(Pose.Aim.Z);
}

void AMenu3DDirector::FocusSelectedStop(float Duration)
{
	AMenuChapterStop* Stop = GetSelectedStop();
	Stop->SetFocused(true);
	SelectedLevel = Stop->GetStartLevel();
	BeginFocusMove(Duration);
	UpdateSkyBackdrop();
	UpdatePresentation();
	OnSelectionChanged.Broadcast(Stop, SelectedLevel);
}

void AMenu3DDirector::BeginFocusMove(float Duration)
{
	AMenuChapterStop* Stop = GetSelectedStop();
	bEnteringInterior = false;
	bLeavingToTitle = false;
	bHoldingApproach = false;
	bCaveEnterMouth = false;
	bCaveLeaveMouth = false;
	PendingStop = INDEX_NONE;
	if (Stop && Stop->HasApproachCamera())
	{
		bEnteringInterior = true;
		StartMove(MakePose(Stop->ApproachCamera->GetComponentTransform(), Stop->ApproachCamera->FieldOfView), Duration);
		return;
	}

	StartMove(MakePose(Stop->ViewCamera->GetComponentTransform(), Stop->ViewCamera->FieldOfView), Duration);
}

FTransform AMenu3DDirector::CaveMouthPose(const AMenuChapterStop& Stop) const
{
	const FVector Approach = Stop.ApproachCamera->GetComponentLocation();
	const FVector Interior = Stop.ViewCamera->GetComponentLocation();
	FVector Mouth = FMath::Lerp(Approach, Interior, 0.42f);
	Mouth.Z = 160.0f;
	const FRotator Rotation = (Interior - Mouth).Rotation();
	return FTransform(Rotation, Mouth);
}

void AMenu3DDirector::ContinueFocusMove()
{
	if (bEnteringInterior)
	{
		bEnteringInterior = false;
		bHoldingApproach = true;
		ApproachHold = 0.85f;
		return;
	}

	if (bCaveEnterMouth)
	{
		bCaveEnterMouth = false;
		AMenuChapterStop* CaveStop = GetSelectedStop();
		if (CaveStop)
		{
			StartWorldMove(CaveStop->ViewCamera->GetComponentTransform(), CaveStop->ViewCamera->FieldOfView, ChapterMoveDuration);
			Pose = MakePose(CaveStop->ViewCamera->GetComponentTransform(), CaveStop->ViewCamera->FieldOfView);
			bHoldWorld = true;
		}
		return;
	}

	if (bCaveLeaveMouth)
	{
		bCaveLeaveMouth = false;
		AMenuChapterStop* CaveStop = GetSelectedStop();
		if (CaveStop && CaveStop->HasApproachCamera())
		{
			StartWorldMove(CaveStop->ApproachCamera->GetComponentTransform(), CaveStop->ApproachCamera->FieldOfView, ChapterMoveDuration * 0.55f);
		}
		return;
	}

	if (bHoldWorld && bWorldMove && !bLeavingToTitle && PendingStop == INDEX_NONE)
	{
		bWorldMove = false;
		return;
	}

	if (bWorldMove && PendingStop != INDEX_NONE)
	{
		const int32 NextStop = PendingStop;
		PendingStop = INDEX_NONE;
		bWorldMove = false;
		Pose = MakePose(Camera->GetComponentTransform(), Camera->FieldOfView);
		SelectedStop = NextStop;
		FocusSelectedStop(ChapterMoveDuration);
		return;
	}

	if (bWorldMove && bLeavingToTitle)
	{
		bLeavingToTitle = false;
		bWorldMove = false;
		Pose = MakePose(Camera->GetComponentTransform(), Camera->FieldOfView);
		SetView(EMenu3DView::Title);
		StartMove(MakePose(TitleView->GetComponentTransform(), TitleView->FieldOfView), TitleMoveDuration);
		UpdatePresentation();
	}
}

void AMenu3DDirector::SetView(EMenu3DView NewView)
{
	View = NewView;
	UpdateSkyBackdrop();
	UpdatePresentation();
	OnViewChanged.Broadcast(View);
}

void AMenu3DDirector::UpdatePresentation()
{
	const bool bStarted = View != EMenu3DView::Title;
	for (AMenuChapterStop* Stop : Stops)
	{
		if (Stop)
		{
			Stop->SetMenuStarted(bStarted);
		}
	}

	for (int32 Index = 0; Index < TrailBeads.Num(); ++Index)
	{
		UStaticMeshComponent* Bead = TrailBeads[Index];
		if (!Bead)
		{
			continue;
		}

		const int32 Chapter = TrailBeadChapter.IsValidIndex(Index) ? TrailBeadChapter[Index] : INDEX_NONE;
		const int32 Level = TrailBeadLevel.IsValidIndex(Index) ? TrailBeadLevel[Index] : INDEX_NONE;
		const bool bKnown = Stops.IsValidIndex(Chapter) && Stops[Chapter] && Stops[Chapter]->GetLevelCount() > Level;
		const bool bShow = bStarted && View == EMenu3DView::Chapter && Chapter == SelectedStop && bKnown;
		Bead->SetVisibility(bShow);
		Bead->SetHiddenInGame(!bShow);
	}
}

void AMenu3DDirector::UpdateSkyBackdrop()
{
	const AMenuChapterStop* Stop = GetSelectedStop();
	const bool bShow = View == EMenu3DView::Chapter && Stop && Stop->StopIndex == 2;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("SkyBackdrop")))
		{
			It->SetActorHiddenInGame(!bShow);
			break;
		}
	}
}

void AMenu3DDirector::PlayMenuSound(USoundBase* Sound, float Pitch) const
{
	UGameplayStatics::PlaySound2D(this, Sound, SoundVolume, Pitch);
}

FVector AMenu3DDirector::TrailPoint(const AMenuChapterStop& From, const AMenuChapterStop& To, float Alpha) const
{
	const FVector Start = From.HasApproachCamera() ? From.ApproachCamera->GetComponentLocation() : From.GetActorLocation();
	const FVector End = To.HasApproachCamera() ? To.ApproachCamera->GetComponentLocation() : To.GetActorLocation();
	const FVector Origin = GetActorLocation();
	const FVector StartOffset = Start - Origin;
	const FVector EndOffset = End - Origin;
	const float StartAngle = FMath::Atan2(StartOffset.Y, StartOffset.X);
	const float EndAngle = StartAngle + FMath::FindDeltaAngleRadians(StartAngle, FMath::Atan2(EndOffset.Y, EndOffset.X));
	const float Angle = FMath::Lerp(StartAngle, EndAngle, Alpha);
	const float Radius = FMath::Lerp(StartOffset.Size2D(), EndOffset.Size2D(), Alpha) + 1500.0f;
	const float Height = FMath::Lerp(Start.Z, End.Z, Alpha) + 180.0f + FMath::Sin(Alpha * UE_PI) * 80.0f;
	return Origin + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Height - Origin.Z);
}

void AMenu3DDirector::RebuildTrail()
{
	for (UStaticMeshComponent* Bead : TrailBeads)
	{
		if (Bead)
		{
			Bead->DestroyComponent();
		}
	}
	TrailBeads.Reset();
	TrailBeadMaterials.Reset();
	TrailBeadChapter.Reset();
	TrailBeadLevel.Reset();

	if (!TrailBeadMesh)
	{
		TrailBeadMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Prototypes/Menu3D/Meshes/SM_Menu3D_Bead.SM_Menu3D_Bead"));
	}
	if (!TrailBeadMaterial)
	{
		TrailBeadMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Prototypes/Menu3D/Materials/M_Menu3D_Beacon.M_Menu3D_Beacon"));
	}
	if (!TrailBeadMesh || !TrailBeadMaterial)
	{
		return;
	}

	for (int32 Chapter = 0; Chapter + 1 < Stops.Num(); ++Chapter)
	{
		const AMenuChapterStop* From = Stops[Chapter];
		const AMenuChapterStop* To = Stops[Chapter + 1];
		const int32 Count = FMath::Clamp(From->GetLevelCount(), 0, MaxTrailBeads);
		for (int32 Level = 0; Level < Count; ++Level)
		{
			const float Alpha = static_cast<float>(Level + 1) / static_cast<float>(Count + 1);
			UStaticMeshComponent* Bead = NewObject<UStaticMeshComponent>(this);
			Bead->SetStaticMesh(TrailBeadMesh);
			Bead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bead->SetCastShadow(false);
			Bead->SetupAttachment(RootComponent);
			Bead->RegisterComponent();
			const FVector Eye = From->ViewCamera->GetComponentLocation();
			const FVector Portal = From->GetActorLocation();
			const FVector Forward = (Portal - Eye).GetSafeNormal();
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
			const float Side = From->HasApproachCamera() ? -1.0f : 1.0f;
			const FVector Point = Portal + Right * Side * (180.0f + Level * 72.0f) - Forward * 160.0f + FVector(0.0f, 0.0f, 110.0f + Level * 12.0f);
			Bead->SetWorldLocation(Point);
			Bead->SetWorldScale3D(FVector(TrailBeadSize / 28.0f));
			Bead->SetVisibility(false);
			Bead->SetHiddenInGame(true);

			UMaterialInstanceDynamic* Material = Bead->CreateDynamicMaterialInstance(0, TrailBeadMaterial);
			const bool bLit = From->IsLevelUnlocked(Level);
			if (Material)
			{
				Material->SetVectorParameterValue(TEXT("Colour"), bLit ? TrailLitColour : TrailDimColour);
				Material->SetScalarParameterValue(TEXT("Glow"), bLit ? 6.0f : 0.35f);
			}

			TrailBeads.Add(Bead);
			TrailBeadMaterials.Add(Material);
			TrailBeadChapter.Add(Chapter);
			TrailBeadLevel.Add(Level);
		}
	}
}
