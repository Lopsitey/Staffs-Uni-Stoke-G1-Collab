// Fill out your copyright notice in the Description page of Project Settings.


#include "Grid/GridDataWorldSubsystem.h"

#include "Grid/CPPCell.h"
#include "Grid/ICell.h"

#include "Components/ActorComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
	// Generous upper bound so a missed RemoveBusySource cannot hold player input forever.
	constexpr double BusySourceTimeoutSeconds = 10.0;

	const AActor* GetBusySourceActor(const UObject* Source)
	{
		if (const AActor* Actor = Cast<AActor>(Source))
		{
			return Actor;
		}
		if (const UActorComponent* Component = Cast<UActorComponent>(Source))
		{
			return Component->GetOwner();
		}
		return Source->GetTypedOuter<AActor>();
	}
}

void UGridDataWorldSubsystem::AddTagToCell(FVector2D Key, FGameplayTagContainer TagsToAdd)
{

	if(DataLayer.Contains(Key))
	{

		UObject* cell = *DataLayer.Find(Key);
		IICell::Execute_AppendCellTags(cell, TagsToAdd);
	}
	
}

bool UGridDataWorldSubsystem::QueryCell(FVector2D Key, FGameplayTagQuery Query)
{

	if(DataLayer.Contains(Key))
	{

		UObject* cell = *DataLayer.Find(Key);
		return IICell::Execute_QueryTags(cell, Query);
	}

	return false;
}
void UGridDataWorldSubsystem::RemoveTagFromCell(FVector2D Key, FGameplayTagContainer TagsToRemove)
{

	if(DataLayer.Contains(Key))
	{

		UObject* cell = *DataLayer.Find(Key);
		IICell::Execute_RemoveCellTags(cell, TagsToRemove);
	}
	
}

UCPPCell* UGridDataWorldSubsystem::GetCellFromDataLayer(FVector2D GridPos, bool& bCellLocated)
{
	if(DataLayer.Contains(GridPos))
	{
		UObject* cell = *DataLayer.Find(GridPos);
		bCellLocated = true;
		return Cast<UCPPCell>(cell);
	}
	bCellLocated = false;
	return nullptr;	
}

UObject* UGridDataWorldSubsystem::GetObjectFromDynamicLayer(FVector2D GridPos, bool& bItemFound)
{

	if(DynamicLayer.Contains(GridPos))
	{

		UObject* cell = *DynamicLayer.Find(GridPos);
		bItemFound = true;
		return cell;
	}
	bItemFound = false;
	return nullptr;
}

void UGridDataWorldSubsystem::RemoveObjectFromDynamicLayer(FVector2D GridPos)
{
	if(DynamicLayer.Contains(GridPos))
	{
		DynamicLayer.Remove(GridPos);
	}
}

void UGridDataWorldSubsystem::AddBusySource(UObject* Source)
{
	if (!IsBusySourceUsable(Source))
	{
		return;
	}
	BusySources.Add(Source, GetWorld()->GetTimeSeconds() + BusySourceTimeoutSeconds);
}

void UGridDataWorldSubsystem::RemoveBusySource(UObject* Source)
{
	if (Source)
	{
		BusySources.Remove(Source);
	}
}

bool UGridDataWorldSubsystem::IsBusy()
{
	PruneBusySources();
	return !BusySources.IsEmpty();
}

void UGridDataWorldSubsystem::ClearBusySources()
{
	BusySources.Reset();
	bAwaitingNewGrid = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (auto It = RetiringLevels.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	// Sublevels stay loaded through their exit animation, so their actors can still start sequences.
	for (ULevel* Level : World->GetLevels())
	{
		if (Level && Level != World->PersistentLevel)
		{
			RetiringLevels.Add(Level);
		}
	}
}

bool UGridDataWorldSubsystem::IsBusySourceUsable(const UObject* Source) const
{
	const UWorld* World = GetWorld();
	if (!IsValid(Source) || !World || World->bIsTearingDown)
	{
		return false;
	}
	if (bAwaitingNewGrid && DataLayer.IsEmpty())
	{
		return false;
	}

	const UActorComponent* Component = Cast<UActorComponent>(Source);
	if (Component && (Component->IsBeingDestroyed() || !Component->GetOwner()))
	{
		return false;
	}

	const AActor* Actor = GetBusySourceActor(Source);
	if (!Actor)
	{
		return true;
	}
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !Actor->HasActorBegunPlay())
	{
		return false;
	}

	ULevel* Level = Actor->GetLevel();
	if (!Level || Level->bIsBeingRemoved || RetiringLevels.Contains(Level))
	{
		return false;
	}

	if (Level != World->PersistentLevel)
	{
		for (const ULevelStreaming* Streaming : World->GetStreamingLevels())
		{
			if (Streaming && Streaming->GetLoadedLevel() == Level)
			{
				return Streaming->ShouldBeLoaded() && Streaming->ShouldBeVisible();
			}
		}
	}
	return true;
}

void UGridDataWorldSubsystem::PruneBusySources()
{
	if (BusySources.IsEmpty())
	{
		return;
	}

	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	for (auto It = BusySources.CreateIterator(); It; ++It)
	{
		if (Now >= It.Value() || !IsBusySourceUsable(It.Key().Get()))
		{
			It.RemoveCurrent();
		}
	}
}
