// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Menu3D/Menu3DDirector.h"
#include "Menu3DPanelWidget.generated.h"

class UButton;
class UImage;
class UTexture2D;

/**
 * Overlay panel that slides and fades in while the director is in VisibleView.
 * Any of the named buttons a layout includes are wired to the director.
 */
UCLASS(Abstract)
class G1COLLAB_API UMenu3DPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu3D")
	EMenu3DView VisibleView = EMenu3DView::Title;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu3D")
	FVector2D HiddenOffset = FVector2D(0.0, 80.0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu3D", meta = (ClampMin = "0.0"))
	float ShowDelay = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu3D", meta = (ClampMin = "0.01"))
	float ShowDuration = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu3D", meta = (ClampMin = "0.01"))
	float HideDuration = 0.18f;

	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Show(float Delay = 0.0f);
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Hide();
	UFUNCTION(BlueprintCallable, Category = "Menu3D")
	void Shake() { ShakeTime = ShakeDuration; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeOnHidden() {}

	bool IsFullyHidden() const { return SlideAlpha <= 0.0f; }
	UImage* MakeIcon(UTexture2D* Texture, const FVector2D& Size) const;

	UPROPERTY(BlueprintReadOnly, Category = "Menu3D")
	TObjectPtr<AMenu3DDirector> Director;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> PreviousButton;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> NextButton;

private:
	UFUNCTION()
	void HandleViewChanged(EMenu3DView View);

	void ApplySlide();

	static constexpr float ShakeDuration = 0.35f;

	bool bShown = false;
	float DelayRemaining = 0.0f;
	float SlideAlpha = 0.0f;
	float ShakeTime = 0.0f;
};
