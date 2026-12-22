// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Menu3D/Menu3DPanelWidget.h"
#include "Menu3DChapterCardWidget.generated.h"

class UHorizontalBox;
class UImage;
class UTextBlock;
class UTexture2D;

/**
 * Card describing the selected chapter. Slides out and back in when the selection moves to another stop.
 */
UCLASS(Abstract)
class G1COLLAB_API UMenu3DChapterCardWidget : public UMenu3DPanelWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	TObjectPtr<UTexture2D> LevelPip;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	FVector2D LevelPipSize = FVector2D(26.0, 44.0);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	FLinearColor ReachedColour = FLinearColor(1.0f, 0.85f, 0.35f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	FLinearColor UnreachedColour = FLinearColor(0.05f, 0.06f, 0.14f, 0.7f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu3D")
	FLinearColor LockedArtTint = FLinearColor(0.06f, 0.06f, 0.12f);

	UFUNCTION(BlueprintImplementableEvent, Category = "Menu3D")
	void OnCardUpdated(AMenuChapterStop* Stop, int32 LevelIndex);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnHidden() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NumberText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> NameImage;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ArtImage;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> AccentImage;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> LevelPips;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> UnlockedGroup;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LockedGroup;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> CompletedMark;

private:
	UFUNCTION()
	void HandleSelectionChanged(AMenuChapterStop* Stop, int32 LevelIndex);
	UFUNCTION()
	void HandleConfirmDenied(AMenuChapterStop* Stop, int32 LevelIndex);

	void UpdateCard();
	void UpdateLevelPips(const AMenuChapterStop& Stop, int32 SelectedLevel);

	UPROPERTY()
	TObjectPtr<AMenuChapterStop> ShownStop;
};
