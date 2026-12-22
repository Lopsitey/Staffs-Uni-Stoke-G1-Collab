// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu3D/Menu3DChapterCardWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Menu3D/MenuChapterStop.h"

#define LOCTEXT_NAMESPACE "Menu3D"

namespace
{
	void SetShown(UWidget* Widget, bool bShown)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	void SetTextIfBound(UTextBlock* TextBlock, const FText& Text)
	{
		if (TextBlock)
		{
			TextBlock->SetText(Text);
		}
	}
}

void UMenu3DChapterCardWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (Director)
	{
		Director->OnSelectionChanged.AddUniqueDynamic(this, &UMenu3DChapterCardWidget::HandleSelectionChanged);
		Director->OnConfirmDenied.AddUniqueDynamic(this, &UMenu3DChapterCardWidget::HandleConfirmDenied);
		UpdateCard();
	}
}

void UMenu3DChapterCardWidget::NativeDestruct()
{
	if (Director)
	{
		Director->OnSelectionChanged.RemoveAll(this);
		Director->OnConfirmDenied.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UMenu3DChapterCardWidget::HandleSelectionChanged(AMenuChapterStop* Stop, int32 LevelIndex)
{
	if (IsFullyHidden())
	{
		UpdateCard();
	}
	else if (Stop == ShownStop)
	{
		UpdateCard();
		Show();
	}
	else
	{
		Hide();
	}
}

void UMenu3DChapterCardWidget::HandleConfirmDenied(AMenuChapterStop* Stop, int32 LevelIndex)
{
	Shake();
}

void UMenu3DChapterCardWidget::NativeOnHidden()
{
	UpdateCard();
	if (Director->GetView() == VisibleView)
	{
		Show();
	}
}

void UMenu3DChapterCardWidget::UpdateCard()
{
	ShownStop = Director->GetSelectedStop();
	if (!ShownStop)
	{
		return;
	}

	const bool bUnlocked = ShownStop->IsUnlocked();
	const int32 SelectedLevel = Director->GetSelectedLevel();

	SetTextIfBound(NumberText, ShownStop->ChapterNumber);
	SetTextIfBound(NameText, ShownStop->DisplayName);
	SetShown(NameText, !ShownStop->NameTexture);
	SetShown(NameImage, ShownStop->NameTexture != nullptr);
	if (NameImage && ShownStop->NameTexture)
	{
		NameImage->SetBrushFromTexture(ShownStop->NameTexture);
	}
	if (ArtImage)
	{
		ArtImage->SetBrushFromTexture(ShownStop->CardArt);
		ArtImage->SetColorAndOpacity(bUnlocked ? FLinearColor::White : LockedArtTint);
	}
	if (AccentImage)
	{
		AccentImage->SetColorAndOpacity(ShownStop->AccentColour);
	}

	SetShown(UnlockedGroup, bUnlocked);
	SetShown(LockedGroup, !bUnlocked);
	SetShown(CompletedMark, ShownStop->IsCompleted());

	if (!bUnlocked)
	{
		SetTextIfBound(StatusText, LOCTEXT("Locked", "Locked"));
	}
	else if (ShownStop->IsCompleted())
	{
		SetTextIfBound(StatusText, LOCTEXT("Complete", "Chapter complete"));
	}
	else
	{
		SetTextIfBound(StatusText, FText::Format(LOCTEXT("LevelsReached", "{0} / {1} levels reached"), ShownStop->GetLevelsReached(), ShownStop->GetLevelCount()));
	}
	SetTextIfBound(LevelText, FText::Format(LOCTEXT("LevelTitle", "{0}. {1}"), SelectedLevel + 1, ShownStop->GetLevelTitle(SelectedLevel)));
	UpdateLevelPips(*ShownStop, SelectedLevel);

	OnCardUpdated(ShownStop, SelectedLevel);
}

void UMenu3DChapterCardWidget::UpdateLevelPips(const AMenuChapterStop& Stop, int32 SelectedLevel)
{
	if (!LevelPips)
	{
		return;
	}

	if (LevelPips->GetChildrenCount() != Stop.GetLevelCount())
	{
		LevelPips->ClearChildren();
		for (int32 Level = 0; Level < Stop.GetLevelCount(); ++Level)
		{
			LevelPips->AddChildToHorizontalBox(MakeIcon(LevelPip, LevelPipSize))->SetPadding(FMargin(7.0f, 0.0f));
		}
	}

	for (int32 Level = 0; Level < Stop.GetLevelCount(); ++Level)
	{
		UImage* Pip = CastChecked<UImage>(LevelPips->GetChildAt(Level));
		Pip->SetColorAndOpacity(Stop.IsLevelUnlocked(Level) ? ReachedColour : UnreachedColour);
		Pip->SetRenderScale(FVector2D(Level == SelectedLevel && Stop.IsUnlocked() ? 1.35 : 0.85));
	}
}

#undef LOCTEXT_NAMESPACE
