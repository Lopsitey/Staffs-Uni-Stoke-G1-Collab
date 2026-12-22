// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Menu3D/Menu3DPanelWidget.h"
#include "Menu3DChapterStripWidget.generated.h"

class UHorizontalBox;
class UImage;

/**
 * Row of chapter icons, the selected one swells.
 */
UCLASS(Abstract)
class G1COLLAB_API UMenu3DChapterStripWidget : public UMenu3DPanelWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	FVector2D IconSize = FVector2D(54.0, 78.0);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	float IconPadding = 18.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	float SelectedScale = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	FLinearColor LockedTint = FLinearColor(0.16f, 0.16f, 0.30f, 0.9f);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> IconRow;

private:
	UPROPERTY()
	TArray<TObjectPtr<UImage>> Icons;
};
