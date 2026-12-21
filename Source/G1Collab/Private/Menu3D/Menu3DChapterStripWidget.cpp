// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu3D/Menu3DChapterStripWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Menu3D/MenuChapterStop.h"

void UMenu3DChapterStripWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!Director)
	{
		return;
	}

	IconRow->ClearChildren();
	Icons.Reset();
	for (const AMenuChapterStop* Stop : Director->GetStops())
	{
		UImage* Icon = MakeIcon(Stop->Icon, IconSize);
		IconRow->AddChildToHorizontalBox(Icon)->SetPadding(FMargin(IconPadding, 0.0f));
		Icons.Add(Icon);
	}
}

void UMenu3DChapterStripWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!Director)
	{
		return;
	}

	const AMenuChapterStop* SelectedStop = Director->GetSelectedStop();
	for (int32 Index = 0; Index < Icons.Num(); ++Index)
	{
		const AMenuChapterStop* Stop = Director->GetStops()[Index];
		const float Scale = Icons[Index]->GetRenderTransform().Scale.X;
		Icons[Index]->SetRenderScale(FVector2D(FMath::FInterpTo(Scale, Stop == SelectedStop ? SelectedScale : 0.85f, InDeltaTime, 12.0f)));
		Icons[Index]->SetColorAndOpacity(Stop->IsUnlocked() ? FLinearColor::White : LockedTint);
	}
}
