// Fill out your copyright notice in the Description page of Project Settings.


#include "CppHelperFuncs.h"

#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "RHIFeatureLevel.h"

namespace
{
	// Matches BP_GridUtil::WorldToGridPos default step.
	constexpr float DropGridSize = 100.f;

	AActor* ResolveActor(const UObject* WorldContextObject, AActor* Actor)
	{
		if (IsValid(Actor))
		{
			return Actor;
		}

		if (const AActor* ContextActor = Cast<AActor>(WorldContextObject))
		{
			return const_cast<AActor*>(ContextActor);
		}

		if (const UActorComponent* ContextComponent = Cast<UActorComponent>(WorldContextObject))
		{
			return ContextComponent->GetOwner();
		}

		return nullptr;
	}
}

bool UCppHelperFuncs::IsRunningSM5()
{
	return GMaxRHIFeatureLevel == ERHIFeatureLevel::SM5;
}

double UCppHelperFuncs::GetGridBasedAnimDelay(const UObject* WorldContextObject, AActor* Actor, double MinDelay, double MaxDelay)
{
	const double Lo = FMath::Min(MinDelay, MaxDelay);
	const double Hi = FMath::Max(MinDelay, MaxDelay);
	if (FMath::IsNearlyEqual(Lo, Hi))
	{
		return Lo;
	}

	AActor* ResolvedActor = ResolveActor(WorldContextObject, Actor);
	if (!IsValid(ResolvedActor))
	{
		return Lo;
	}

	const FVector Snapped = ResolvedActor->GetActorLocation().GridSnap(DropGridSize);
	const int32 GridX = FMath::RoundToInt(Snapped.X / DropGridSize);
	const int32 GridY = FMath::RoundToInt(Snapped.Y / DropGridSize);
	const uint32 Hash = HashCombine(GetTypeHash(GridX), GetTypeHash(GridY));
	const double Alpha = static_cast<double>(Hash & 0x00FFFFFFu) / static_cast<double>(0x00FFFFFFu);
	return FMath::Lerp(Lo, Hi, Alpha);
}
