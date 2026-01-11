#include "SlicePlayerController.h"
#include "SliceStereoLayerComponent.h"

#include "Components/SceneComponent.h"
#include "Components/WidgetComponent.h"

#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"

#include "ThreatHUDWidget.h"

ASlicePlayerController::ASlicePlayerController()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	ThreatWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("ThreatWidgetComponent"));
	ThreatWidgetComponent->SetupAttachment(SceneRoot);
	ThreatWidgetComponent->SetWidgetSpace(EWidgetSpace::World);
	ThreatWidgetComponent->SetDrawAtDesiredSize(false);
	ThreatWidgetComponent->SetTwoSided(true);
	ThreatWidgetComponent->SetTickWhenOffscreen(true);
	ThreatWidgetComponent->SetCastShadow(false);
	ThreatWidgetComponent->SetVisibility(true);

	ThreatStereoLayer = CreateDefaultSubobject<USliceStereoLayerComponent>(TEXT("ThreatStereoLayer"));
	ThreatStereoLayer->SetupAttachment(SceneRoot);

	// We are feeding a RenderTarget directly, so it is effectively "live".
	ThreatStereoLayer->bLiveTexture = true;
	ThreatStereoLayer->bNoAlphaChannel = false;

	ThreatStereoLayer->SetPriority(LayerPriority);
	ThreatStereoLayer->SetQuadSize(LayerQuadSize);
	ThreatStereoLayer->SetLayerType(SLT_FaceLocked);
}

void ASlicePlayerController::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Warning, TEXT("SlicePC BeginPlay: ThreatUIEnabled=%d WidgetClass=%s"),
		bThreatUIEnabled ? 1 : 0, *GetNameSafe(ThreatWidgetClass));

	CreateThreatUIIfNeeded();

	if (ThreatStereoLayer)
	{
		ThreatStereoLayer->SetRelativeLocation(FVector(LayerDistanceCm, WidgetOffset.X, WidgetOffset.Y));
		ThreatStereoLayer->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void ASlicePlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bThreatUIEnabled)
	{
		if (ThreatStereoLayer)
		{
			ThreatStereoLayer->SetVisibility(false);
		}
		return;
	}

	CreateThreatUIIfNeeded();

	// Preview mode: drives SetThreatRing() just like gameplay would.
	if (bPreviewThreatRing && ThreatWidget)
	{
		PreviewTime += DeltaSeconds;

		PreviewAngleDeg = FMath::Fmod(PreviewAngleDeg + PreviewSpinSpeedDegPerSec * DeltaSeconds, 360.0f);
		const float Rad = FMath::DegreesToRadians(PreviewAngleDeg);

		const FVector2D Dir(FMath::Sin(Rad), FMath::Cos(Rad));

		const float Pulse = 0.5f + 0.5f * FMath::Sin(PreviewTime * 2.0f * PI * PreviewPulseSpeedHz);
		const float Intensity = FMath::Clamp(PreviewIntensity * (0.6f + 0.4f * Pulse), 0.0f, 1.0f);

		SetThreatRing(Dir, Intensity, PreviewConeHalfAngleDeg);
	}

	// Optional: throttle redraw cost (only active when enabled)
	if (bUseRedrawThrottle && bPendingThreatUpdate && ThreatWidgetComponent && ThreatWidget)
	{
		const float Interval = (MaxRedrawHz > 0.0f) ? (1.0f / MaxRedrawHz) : 0.0f;

		if (Interval <= 0.0f)
		{
			ApplyThreatToWidgetAndRedraw(PendingThreatDir, PendingIntensity, PendingConeHalfAngleDeg);
			bPendingThreatUpdate = false;
			RedrawAccumulator = 0.0f;
		}
		else
		{
			RedrawAccumulator += DeltaSeconds;
			if (RedrawAccumulator >= Interval)
			{
				RedrawAccumulator = 0.0f;
				ApplyThreatToWidgetAndRedraw(PendingThreatDir, PendingIntensity, PendingConeHalfAngleDeg);
				bPendingThreatUpdate = false;
			}
		}
	}
}

void ASlicePlayerController::CreateThreatUIIfNeeded()
{
	if (!ThreatStereoLayer || !ThreatWidgetComponent)
	{
		return;
	}

	ThreatStereoLayer->SetVisibility(true);

	if (!ThreatWidget && ThreatWidgetClass)
	{
		ThreatWidget = CreateWidget<UThreatHUDWidget>(this, ThreatWidgetClass);
		if (!ThreatWidget)
		{
			UE_LOG(LogTemp, Warning, TEXT("SlicePC: Failed to create ThreatWidget from %s"), *GetNameSafe(ThreatWidgetClass));
			return;
		}

		ThreatWidgetComponent->SetWidgetSpace(EWidgetSpace::World);
		ThreatWidgetComponent->SetWidget(ThreatWidget);
		ThreatWidgetComponent->SetDrawSize(FVector2D((float)ThreatRTSize.X, (float)ThreatRTSize.Y));

		ThreatWidgetComponent->SetManuallyRedraw(true);
		ThreatWidgetComponent->SetRedrawTime(0.f);
		ThreatWidgetComponent->RequestRedraw();
		ThreatWidgetComponent->MarkRenderStateDirty();

		UE_LOG(LogTemp, Warning, TEXT("SlicePC: ThreatWidget created: %s"), *GetNameSafe(ThreatWidget));
	}

	if (!ThreatRenderTarget)
	{
		ThreatRenderTarget = ThreatWidgetComponent->GetRenderTarget();
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: WidgetComponent RT=%s"), *GetNameSafe(ThreatRenderTarget));

		if (ThreatRenderTarget)
		{
			UE_LOG(LogTemp, Warning, TEXT("SlicePC: RT ready %s (%dx%d)"),
				*GetNameSafe(ThreatRenderTarget), ThreatRenderTarget->SizeX, ThreatRenderTarget->SizeY);

			ThreatStereoLayer->SetTexture(ThreatRenderTarget);

			// Optional safety poke. This should not be required if bLiveTexture=true,
			// but it can help on the first frame.
			ThreatStereoLayer->MarkTextureForUpdate();
		}
	}
}

void ASlicePlayerController::ApplyThreatToWidgetAndRedraw(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg)
{
	if (!ThreatWidget)
	{
		return;
	}

	ThreatWidget->SetThreatRing(ThreatDir, Intensity, ConeHalfAngleDeg);

	if (ThreatWidgetComponent)
	{
		ThreatWidgetComponent->RequestRedraw();
	}

	// Optional safety poke; should be cheap and avoids “stale first frame” issues.
	if (ThreatStereoLayer)
	{
		ThreatStereoLayer->MarkTextureForUpdate();
	}
}

void ASlicePlayerController::SetThreatRing(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg)
{
	if (!bThreatUIEnabled)
	{
		return;
	}

	CreateThreatUIIfNeeded();

	if (!ThreatWidget)
	{
		return;
	}

	// Sanitize inputs (prevents NaNs from breaking your material)
	FVector2D Dir = ThreatDir;
	if (!Dir.Normalize())
	{
		Dir = FVector2D(0.0f, 1.0f);
	}

	const float I = FMath::Clamp(Intensity, 0.0f, 1.0f);
	const float A = FMath::Clamp(ConeHalfAngleDeg, 1.0f, 90.0f);

	// Default behavior (matches your working scripts): update immediately.
	if (!bUseRedrawThrottle)
	{
		ApplyThreatToWidgetAndRedraw(Dir, I, A);
		return;
	}

	// Throttled behavior: store latest and let Tick redraw at capped rate.
	PendingThreatDir = Dir;
	PendingIntensity = I;
	PendingConeHalfAngleDeg = A;
	bPendingThreatUpdate = true;
}

void ASlicePlayerController::EnsureRenderTarget()
{
	if (ThreatRenderTarget)
	{
		return;
	}

	UTextureRenderTarget2D* RT = ThreatWidgetComponent ? ThreatWidgetComponent->GetRenderTarget() : nullptr;
	UE_LOG(LogTemp, Warning, TEXT("SlicePC: WidgetComponent RT=%s"), *GetNameSafe(RT));

	if (!RT)
	{
		return;
	}

	ThreatRenderTarget = RT;
}


