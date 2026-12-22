// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu3D/Menu3DPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

void UMenu3DPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Director = GetOwningPlayerPawn<AMenu3DDirector>();
	if (!Director)
	{
		return;
	}

	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.AddUniqueDynamic(Director.Get(), &AMenu3DDirector::Confirm);
	}
	if (BackButton)
	{
		BackButton->OnClicked.AddUniqueDynamic(Director.Get(), &AMenu3DDirector::Back);
	}
	if (PreviousButton)
	{
		PreviousButton->OnClicked.AddUniqueDynamic(Director.Get(), &AMenu3DDirector::Previous);
	}
	if (NextButton)
	{
		NextButton->OnClicked.AddUniqueDynamic(Director.Get(), &AMenu3DDirector::Next);
	}

	SetVisibility(ESlateVisibility::Collapsed);
	Director->OnViewChanged.AddUniqueDynamic(this, &UMenu3DPanelWidget::HandleViewChanged);
	HandleViewChanged(Director->GetView());
}

void UMenu3DPanelWidget::NativeDestruct()
{
	if (Director)
	{
		Director->OnViewChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UMenu3DPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!Director)
	{
		return;
	}

	ShakeTime = FMath::Max(ShakeTime - InDeltaTime, 0.0f);
	DelayRemaining = FMath::Max(DelayRemaining - InDeltaTime, 0.0f);

	const bool bSlideIn = bShown && DelayRemaining <= 0.0f;
	SlideAlpha = FMath::FInterpConstantTo(SlideAlpha, bSlideIn ? 1.0f : 0.0f, InDeltaTime, 1.0f / (bSlideIn ? ShowDuration : HideDuration));
	ApplySlide();

	if (!bShown && IsFullyHidden())
	{
		SetVisibility(ESlateVisibility::Collapsed);
		NativeOnHidden();
	}
}

void UMenu3DPanelWidget::Show(float Delay)
{
	bShown = true;
	DelayRemaining = Delay;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ApplySlide();
}

void UMenu3DPanelWidget::Hide()
{
	bShown = false;
	if (GetVisibility() != ESlateVisibility::Collapsed)
	{
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

UImage* UMenu3DPanelWidget::MakeIcon(UTexture2D* Texture, const FVector2D& Size) const
{
	// UImage ignores SetDesiredSizeOverride until it has been built, so the size goes on the brush
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	Brush.SetImageSize(Size);

	UImage* Icon = WidgetTree->ConstructWidget<UImage>();
	Icon->SetBrush(Brush);
	return Icon;
}

void UMenu3DPanelWidget::HandleViewChanged(EMenu3DView View)
{
	if (View == VisibleView)
	{
		Show(ShowDelay);
	}
	else
	{
		Hide();
	}
}

void UMenu3DPanelWidget::ApplySlide()
{
	const float Eased = 1.0f - FMath::Cube(1.0f - SlideAlpha);
	const float ShakeOffset = FMath::Sin(ShakeTime * 55.0f) * 14.0f * ShakeTime / ShakeDuration;
	SetRenderTranslation(HiddenOffset * (1.0f - Eased) + FVector2D(ShakeOffset, 0.0));
	SetRenderOpacity(Eased);
}
