// Fill out your copyright notice in the Description page of Project Settings.

#pragma once
#include "GameplayTagContainer.h"

class UCPPCell;
class ULevel;

UENUM()
enum ELayerType
{
	Datalayer,
	DynamicLayer,
};


#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GridDataWorldSubsystem.generated.h"

UDELEGATE()
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAllCellsFoundSigniture);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSunUpdate);

/**
 * 
 */
UCLASS()
class G1COLLAB_API UGridDataWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()


	//Cell Modification
	UFUNCTION(BlueprintCallable)
	void AddTagToCell(FVector2D Key, FGameplayTagContainer TagsToAdd);
	UFUNCTION(BlueprintCallable)
	bool QueryCell(FVector2D Key, FGameplayTagQuery Query);
	UFUNCTION(BlueprintCallable)
	void RemoveTagFromCell(FVector2D Key, FGameplayTagContainer TagsToRemove);

	//CellManagement
	UFUNCTION(BlueprintCallable)
	void AddCellToDataLayer(FVector2D GridPos, UObject* cell) {DataLayer.Add(GridPos,cell);}
	UFUNCTION(BlueprintCallable)
	UCPPCell* GetCellFromDataLayer(FVector2D GridPos, bool& bCellLocated);
	UFUNCTION(BlueprintCallable)
	void ClearDataLayer(){DataLayer.Empty(); ClearBusySources();}
	
	UFUNCTION(BlueprintCallable)
	FORCEINLINE void OverrideDataLayer(TMap<FVector2D,UObject*> newLayer ){DataLayer = newLayer;};


	//DynamicLayer
	UFUNCTION(BlueprintCallable)
	void AddObjectToDynamicLayer(FVector2D GridPos, UObject* cell) {DynamicLayer.Add(GridPos,cell);}
	UFUNCTION(BlueprintCallable)
	UObject* GetObjectFromDynamicLayer(FVector2D GridPos,bool& bItemFound);
	UFUNCTION(BlueprintCallable)
	void RemoveObjectFromDynamicLayer(FVector2D GridPos);
	UFUNCTION(BlueprintCallable)
	void ClearDynamicLayer() {DynamicLayer.Empty();};

	UFUNCTION(BlueprintCallable)
	void ClearSystem(){DynamicLayer.Empty(); DataLayer.Empty(); ClearBusySources();};
	UFUNCTION(BlueprintCallable)	
	TMap<FVector2D,UObject*> GetDataLayer() {return DataLayer;}
	UFUNCTION(BlueprintCallable)	
	TMap<FVector2D,UObject*> GetDynamicLayer() {return DynamicLayer;}
	
	
	
	UPROPERTY(VisibleAnywhere)
	TMap<FVector2D,UObject*> DataLayer;
	UPROPERTY(VisibleAnywhere)
	TMap<FVector2D,UObject*> DynamicLayer;

	//Busy sources and the game time at which each one expires
	TMap<TWeakObjectPtr<UObject>, double> BusySources;
	//Sublevels that were loaded when the grid was cleared and are waiting to be torn down
	TSet<TWeakObjectPtr<ULevel>> RetiringLevels;
	bool bAwaitingNewGrid = false;

	void ClearBusySources();
	bool IsBusySourceUsable(const UObject* Source) const;
	void PruneBusySources();

	public:
	//Marks Source as busy, holding player input until RemoveBusySource is called with the same object.
	//Repeated calls with the same Source keep a single entry and refresh its safety timeout.
	UFUNCTION(BlueprintCallable, Category = "Grid|Busy", meta = (DefaultToSelf = "Source"))
	void AddBusySource(UObject* Source);
	UFUNCTION(BlueprintCallable, Category = "Grid|Busy", meta = (DefaultToSelf = "Source"))
	void RemoveBusySource(UObject* Source);
	UFUNCTION(BlueprintPure, Category = "Grid|Busy")
	bool IsBusy();
	//True when no busy sources are registered.
	UFUNCTION(BlueprintPure, Category = "Grid|Busy")
	bool IsIdle() {return !IsBusy();}

	UPROPERTY(BlueprintAssignable,BlueprintCallable)
	FAllCellsFoundSigniture OnAllCellsFound;
	UPROPERTY(BlueprintAssignable,BlueprintCallable)
	FOnSunUpdate OnSunUpdate;
};
