#include "ShellCoreSliceTarget.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/CollisionProfile.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"

#include "SliceHitGateComponent.h"
#include "SliceableVfxComponent.h"

AShellCoreSliceTarget::AShellCoreSliceTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	ShellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShellMesh"));
	ShellMesh->SetupAttachment(Root);

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	CoreMesh->SetupAttachment(ShellMesh);

	ShellProc = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ShellProc"));
	ShellProc->SetupAttachment(Root);

	ShellProcOtherHalf = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ShellProcOtherHalf"));
	ShellProcOtherHalf->SetupAttachment(Root);

	SliceHitGate = CreateDefaultSubobject<USliceHitGateComponent>(TEXT("SliceHitGate"));

	ShellVfx = CreateDefaultSubobject<USliceableVfxComponent>(TEXT("ShellVfx"));
	CoreVfx = CreateDefaultSubobject<USliceableVfxComponent>(TEXT("CoreVfx"));

	ConfigureComponents();
}

void AShellCoreSliceTarget::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	ForceProcKinematicDefaults();
	ForceCoreInvulnerableWhileShellAlive();
}

void AShellCoreSliceTarget::BeginPlay()
{
	Super::BeginPlay();

	ForceProcKinematicDefaults();

	bShrinking = false;
	ShrinkT = 0.0f;
	ShrinkDelayRemaining = 0.0f;

	State = EShellCoreState::ShellAlive;

	if (ShellMesh)
	{
		ShellMesh->SetHiddenInGame(false);
		ShellMesh->SetVisibility(true, true);
	}

	SetCoreVisible(bShowCoreWhileShellAlive);

	ConfigureCollisionForShell();
	ForceCoreInvulnerableWhileShellAlive();

	// Pipe actor tuning values into the reusable gate component.
	if (SliceHitGate)
	{
		SliceHitGate->HitCooldownSeconds = HitCooldownSeconds;
		SliceHitGate->bRequireMinSpeed = bRequireMinSpeed;
		SliceHitGate->MinSpeedCmPerSec = MinSpeedCmPerSec;
		SliceHitGate->MinHitSeparationCm = MinHitSeparationCm;
		SliceHitGate->MinNormalDotChange = MinNormalDotChange;
	}
}

void AShellCoreSliceTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bShrinking) return;

	if (ShrinkDelayRemaining > 0.0f)
	{
		ShrinkDelayRemaining -= DeltaSeconds;
		return;
	}

	ShrinkT += (DeltaSeconds / FMath::Max(0.01f, DebrisShrinkDuration));
	const float Alpha = FMath::Clamp(ShrinkT, 0.0f, 1.0f);

	const float S = 1.0f - Alpha;
	const FVector ScaleA = ShellProcInitialScale * S;
	const FVector ScaleB = ShellProcOtherInitialScale * S;

	if (ShellProc) ShellProc->SetWorldScale3D(ScaleA);
	if (ShellProcOtherHalf) ShellProcOtherHalf->SetWorldScale3D(ScaleB);

	if (Alpha >= 1.0f)
	{
		if (bDestroyActorAfterShrink)
		{
			Destroy();
			return;
		}

		bShrinking = false;
		SetActorTickEnabled(false);
	}
}

void AShellCoreSliceTarget::ConfigureComponents()
{
	ShellMesh->SetMobility(EComponentMobility::Movable);
	CoreMesh->SetMobility(EComponentMobility::Movable);
	ShellProc->SetMobility(EComponentMobility::Movable);
	ShellProcOtherHalf->SetMobility(EComponentMobility::Movable);

	ShellMesh->SetGenerateOverlapEvents(false);
	CoreMesh->SetGenerateOverlapEvents(false);
	ShellProc->SetGenerateOverlapEvents(false);
	ShellProcOtherHalf->SetGenerateOverlapEvents(false);

	ShellMesh->SetSimulatePhysics(false);
	CoreMesh->SetSimulatePhysics(false);
	ShellProc->SetSimulatePhysics(false);
	ShellProcOtherHalf->SetSimulatePhysics(false);

	ShellMesh->SetCollisionObjectType(ECC_WorldDynamic);
	CoreMesh->SetCollisionObjectType(ECC_WorldDynamic);
	ShellProc->SetCollisionObjectType(ECC_WorldDynamic);
	ShellProcOtherHalf->SetCollisionObjectType(ECC_WorldDynamic);

	ShellMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ShellMesh->SetCollisionResponseToAllChannels(ECR_Ignore);

	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMesh->SetCollisionResponseToAllChannels(ECR_Ignore);

	ShellProc->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	ShellProc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShellProc->SetCollisionResponseToAllChannels(ECR_Ignore);
	ShellProc->SetHiddenInGame(true);
	ShellProc->SetVisibility(false, true);

	ShellProcOtherHalf->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	ShellProcOtherHalf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShellProcOtherHalf->SetCollisionResponseToAllChannels(ECR_Ignore);
	ShellProcOtherHalf->SetHiddenInGame(true);
	ShellProcOtherHalf->SetVisibility(false, true);

	ShellMesh->SetHiddenInGame(false);
	ShellMesh->SetVisibility(true, true);

	CoreMesh->SetHiddenInGame(false);
	CoreMesh->SetVisibility(true, true);

	ShellProc->bUseAsyncCooking = false;
	ShellProcOtherHalf->bUseAsyncCooking = false;

	ShellProc->bUseComplexAsSimpleCollision = false;
	ShellProcOtherHalf->bUseComplexAsSimpleCollision = false;
}

void AShellCoreSliceTarget::ForceProcKinematicDefaults() const
{
	auto ClampProc = [this](UProceduralMeshComponent* Proc)
		{
			if (!Proc) return;

			Proc->SetSimulatePhysics(false);
			Proc->SetEnableGravity(false);

			Proc->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
			Proc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Proc->SetCollisionResponseToAllChannels(ECR_Ignore);
			Proc->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);

			Proc->BodyInstance.SleepFamily = ESleepFamily::Normal;
			Proc->BodyInstance.bStartAwake = false;

			Proc->RecreatePhysicsState();
		};

	ClampProc(ShellProc);
	ClampProc(ShellProcOtherHalf);
}

void AShellCoreSliceTarget::ForceCoreInvulnerableWhileShellAlive() const
{
	if (!CoreMesh) return;

	if (State == EShellCoreState::ShellAlive)
	{
		CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CoreMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		CoreMesh->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);
	}
}

void AShellCoreSliceTarget::ConfigureCollisionForShell()
{
	if (!ShellMesh) return;

	ShellMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ShellMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ShellMesh->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Block);

	ConfigureCollisionForCoreHidden();
}

void AShellCoreSliceTarget::ConfigureCollisionForCoreHidden()
{
	if (!CoreMesh) return;

	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreMesh->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);
}

void AShellCoreSliceTarget::ConfigureCollisionForCoreExposed()
{
	if (!ShellMesh || !CoreMesh) return;

	ShellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShellMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ShellMesh->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);

	CoreMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CoreMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreMesh->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Block);
}

void AShellCoreSliceTarget::SetCoreVisible(bool bVisible)
{
	if (!CoreMesh) return;
	CoreMesh->SetHiddenInGame(!bVisible);
	CoreMesh->SetVisibility(bVisible, true);
}

void AShellCoreSliceTarget::DisableAllCollision() const
{
	auto DisableComp = [&](UPrimitiveComponent* C)
		{
			if (!C) return;
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCollisionResponseToAllChannels(ECR_Ignore);
			C->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);
		};

	DisableComp(ShellMesh);
	DisableComp(CoreMesh);
	DisableComp(ShellProc);
	DisableComp(ShellProcOtherHalf);
}

void AShellCoreSliceTarget::OnSliced_Implementation(const FSliceContext& Context)
{
	if (State == EShellCoreState::Destroyed) return;

	ForceCoreInvulnerableWhileShellAlive();

	const UPrimitiveComponent* RequiredComp = nullptr;
	const UPrimitiveComponent* RedirectFrom = nullptr;
	const UPrimitiveComponent* RedirectTo = nullptr;

	if (State == EShellCoreState::ShellAlive)
	{
		RequiredComp = ShellMesh;
		RedirectFrom = CoreMesh;
		RedirectTo = ShellMesh;
	}
	else if (State == EShellCoreState::CoreExposed)
	{
		RequiredComp = CoreMesh;
	}

	if (!SliceHitGate)
	{
		if (!Context.HitComponent) return;
		if (RequiredComp && Context.HitComponent != RequiredComp) return;

		if (State == EShellCoreState::ShellAlive) HandleShellHit(Context);
		else if (State == EShellCoreState::CoreExposed) HandleCoreHit(Context);
		return;
	}

	const FSliceGateDecision D = SliceHitGate->TryAccept(
		Context,
		this,
		RequiredComp,
		RedirectFrom,
		RedirectTo
	);

	if (D.Result != ESliceGateResult::Accepted)
	{
		// Optional: show rejection if you want debugging feedback
		// if (ShellVfx) ShellVfx->PlaySliceVfx(Context, ESliceVfxEvent::HitRejected);
		return;
	}

	const FSliceContext& Accepted = D.AcceptedContext;

	if (State == EShellCoreState::ShellAlive)
	{
		HandleShellHit(Accepted);
		return;
	}

	if (State == EShellCoreState::CoreExposed)
	{
		HandleCoreHit(Accepted);
		return;
	}
}

void AShellCoreSliceTarget::HandleShellHit(const FSliceContext& Context)
{
	ShellHP = FMath::Max(0, ShellHP - 1);

	if (ShellVfx)
	{
		ShellVfx->PlaySliceVfx(Context, ESliceVfxEvent::HitAccepted);
	}

	OnShellHit.Broadcast(this, Context);
	BP_OnShellHit(Context);

	if (ShellHP <= 0)
	{
		HandleShellBreak(Context);
	}
}

void AShellCoreSliceTarget::HandleShellBreak(const FSliceContext& Context)
{
	UE_LOG(LogTemp, Warning, TEXT("[ShellCore] Shell break -> fracture + expose core"));

	FractureShellUsingSlice(Context);

	State = EShellCoreState::CoreExposed;
	SetCoreVisible(true);
	ConfigureCollisionForCoreExposed();

	if (ShellVfx)
	{
		ShellVfx->PlaySliceVfx(Context, ESliceVfxEvent::ShellBreak);
	}

	OnShellBroken.Broadcast(this, Context);
	BP_OnShellBroken(Context);
}

void AShellCoreSliceTarget::HandleCoreHit(const FSliceContext& Context)
{
	CoreHP = FMath::Max(0, CoreHP - 1);

	if (CoreVfx)
	{
		CoreVfx->PlaySliceVfx(Context, ESliceVfxEvent::HitAccepted);
	}

	OnCoreHit.Broadcast(this, Context);
	BP_OnCoreHit(Context);

	if (CoreHP <= 0)
	{
		DisableAllCollision();
		HandleCoreDestroyed(Context);
	}
}

void AShellCoreSliceTarget::HandleCoreDestroyed(const FSliceContext& Context)
{
	State = EShellCoreState::Destroyed;

	if (CoreVfx)
	{
		CoreVfx->PlaySliceVfx(Context, ESliceVfxEvent::Destroyed);
	}

	OnCoreDestroyed.Broadcast(this, Context);
	BP_OnCoreDestroyed(Context);

	PerformFinalSlice(Context);

	StartDebrisShrink();
}

void AShellCoreSliceTarget::PerformFinalSlice_Implementation(const FSliceContext& Context)
{
	if (CoreMesh)
	{
		CoreMesh->SetHiddenInGame(true);
		CoreMesh->SetVisibility(false, true);
		CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

// -----------------------------
// Proc fracture helpers (unchanged)
// -----------------------------

void AShellCoreSliceTarget::ApplyProcMaterialsFromStatic(UProceduralMeshComponent* Proc, const UStaticMeshComponent* SrcStatic) const
{
	if (!Proc) return;

	if (SrcStatic)
	{
		const int32 NumMats = SrcStatic->GetNumMaterials();
		for (int32 i = 0; i < NumMats; ++i)
		{
			UMaterialInterface* Mat = SrcStatic->GetMaterial(i);
			if (Mat) Proc->SetMaterial(i, Mat);
		}
	}

	if (!Proc->GetMaterial(0))
	{
		Proc->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));
	}
}

void AShellCoreSliceTarget::ApplyProcRenderDefaults(UProceduralMeshComponent* Proc) const
{
	if (!Proc) return;

	Proc->SetHiddenInGame(false);
	Proc->SetVisibility(true, true);
	Proc->SetMobility(EComponentMobility::Movable);
	Proc->SetGenerateOverlapEvents(false);

	Proc->bUseAsyncCooking = false;
	Proc->bUseComplexAsSimpleCollision = false;

	Proc->UpdateBounds();
	Proc->MarkRenderStateDirty();
}

void AShellCoreSliceTarget::DisableBladeTraceOnProc(UProceduralMeshComponent* Proc) const
{
	if (!Proc) return;
	Proc->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);
}

void AShellCoreSliceTarget::BuildSimpleConvexCollision(UProceduralMeshComponent* Proc) const
{
	if (!Proc) return;

	Proc->bUseAsyncCooking = false;
	Proc->bUseComplexAsSimpleCollision = false;

	Proc->ClearCollisionConvexMeshes();

	TArray<FVector> Verts;
	const int32 NumSections = Proc->GetNumSections();
	for (int32 SectionIdx = 0; SectionIdx < NumSections; ++SectionIdx)
	{
		FProcMeshSection* Section = Proc->GetProcMeshSection(SectionIdx);
		if (!Section) continue;

		for (const FProcMeshVertex& V : Section->ProcVertexBuffer)
		{
			Verts.Add(V.Position);
		}
	}

	if (Verts.Num() < 4)
	{
		const FBoxSphereBounds B = Proc->CalcBounds(FTransform::Identity);
		const FVector C = B.Origin;
		const FVector E = B.BoxExtent;

		Verts.Reset();
		Verts.Reserve(8);
		Verts.Add(C + FVector(+E.X, +E.Y, +E.Z));
		Verts.Add(C + FVector(+E.X, +E.Y, -E.Z));
		Verts.Add(C + FVector(+E.X, -E.Y, +E.Z));
		Verts.Add(C + FVector(+E.X, -E.Y, -E.Z));
		Verts.Add(C + FVector(-E.X, +E.Y, +E.Z));
		Verts.Add(C + FVector(-E.X, +E.Y, -E.Z));
		Verts.Add(C + FVector(-E.X, -E.Y, +E.Z));
		Verts.Add(C + FVector(-E.X, -E.Y, -E.Z));
	}

	Proc->AddCollisionConvexMesh(Verts);
}

void AShellCoreSliceTarget::EnablePhysicsProper(UProceduralMeshComponent* Proc) const
{
	if (!Proc) return;

	if (Proc->GetAttachParent())
	{
		Proc->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	}

	Proc->SetMobility(EComponentMobility::Movable);

	Proc->SetSimulatePhysics(false);
	Proc->SetEnableGravity(true);

	Proc->bUseAsyncCooking = false;
	Proc->bUseComplexAsSimpleCollision = false;

	Proc->SetCollisionObjectType(ECC_PhysicsBody);
	Proc->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Proc->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Proc->SetCollisionResponseToAllChannels(ECR_Block);
	Proc->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);

	Proc->UpdateBounds();
	Proc->MarkRenderStateDirty();

	Proc->RecreatePhysicsState();

	Proc->BodyInstance.SleepFamily = ESleepFamily::Sensitive;
	Proc->BodyInstance.bStartAwake = true;

	Proc->SetSimulatePhysics(true);
	Proc->WakeAllRigidBodies();
}

void AShellCoreSliceTarget::ApplyCapMaterialToLastSection(UProceduralMeshComponent* Proc) const
{
	if (!Proc) return;
	if (!bFillSliceCaps) return;
	if (!CapMaterial) return;

	const int32 NumSections = Proc->GetNumSections();
	if (NumSections <= 0) return;

	Proc->SetMaterial(NumSections - 1, CapMaterial.Get());
}

bool AShellCoreSliceTarget::EnsureShellProcHasMesh()
{
	if (!ShellProc || !ShellMesh) return false;
	if (ShellProc->GetNumSections() > 0) return true;

	ShellProc->SetWorldTransform(ShellMesh->GetComponentTransform());

	UKismetProceduralMeshLibrary::CopyProceduralMeshFromStaticMeshComponent(
		ShellMesh,
		0,
		ShellProc,
		true
	);

	const int32 Sections = ShellProc->GetNumSections();
	UE_LOG(LogTemp, Warning, TEXT("[ShellCore] ShellProc copy sections=%d"), Sections);

	if (Sections <= 0)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[ShellCore] Copy produced 0 sections. Enable 'Allow CPU Access' on the StaticMesh asset used by ShellMesh."));
		return false;
	}

	ApplyProcMaterialsFromStatic(ShellProc, ShellMesh);
	ApplyProcRenderDefaults(ShellProc);

	return true;
}

void AShellCoreSliceTarget::CopyProcMeshSections(UProceduralMeshComponent* Src, UProceduralMeshComponent* Dst) const
{
	if (!Src || !Dst) return;

	Dst->ClearAllMeshSections();

	const int32 NumSections = Src->GetNumSections();
	for (int32 SectionIdx = 0; SectionIdx < NumSections; ++SectionIdx)
	{
		FProcMeshSection* SrcSection = Src->GetProcMeshSection(SectionIdx);
		if (!SrcSection) continue;

		TArray<FVector> Positions;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UV0;
		TArray<FProcMeshTangent> Tangents;
		TArray<FColor> Colors;

		Positions.Reserve(SrcSection->ProcVertexBuffer.Num());
		Normals.Reserve(SrcSection->ProcVertexBuffer.Num());
		UV0.Reserve(SrcSection->ProcVertexBuffer.Num());
		Tangents.Reserve(SrcSection->ProcVertexBuffer.Num());
		Colors.Reserve(SrcSection->ProcVertexBuffer.Num());

		for (const FProcMeshVertex& V : SrcSection->ProcVertexBuffer)
		{
			Positions.Add(V.Position);
			Normals.Add(V.Normal);
			UV0.Add(V.UV0);
			Tangents.Add(V.Tangent);
			Colors.Add(V.Color);
		}

		Triangles.Reserve(SrcSection->ProcIndexBuffer.Num());
		for (int32 Idx : SrcSection->ProcIndexBuffer)
		{
			Triangles.Add(Idx);
		}

		Dst->CreateMeshSection(
			SectionIdx,
			Positions,
			Triangles,
			Normals,
			UV0,
			Colors,
			Tangents,
			false
		);

		Dst->SetMeshSectionVisible(SectionIdx, SrcSection->bSectionVisible);
	}
}

void AShellCoreSliceTarget::RearmProcPhysicsNextTick()
{
	if (!GetWorld()) return;

	FTimerDelegate D;
	D.BindLambda([this]()
		{
			auto WakeOnly = [](UProceduralMeshComponent* Proc)
				{
					if (!Proc) return;
					if (!Proc->IsSimulatingPhysics()) return;
					Proc->WakeAllRigidBodies();
				};

			WakeOnly(ShellProc);
			WakeOnly(ShellProcOtherHalf);
		});

	GetWorld()->GetTimerManager().SetTimerForNextTick(D);
}

void AShellCoreSliceTarget::FractureShellUsingSlice(const FSliceContext& Context)
{
	if (!ShellMesh || !ShellProc || !ShellProcOtherHalf) return;

	ForceProcKinematicDefaults();

	if (!EnsureShellProcHasMesh())
	{
		return;
	}

	ShellMesh->SetHiddenInGame(true);
	ShellMesh->SetVisibility(false, true);
	ShellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShellMesh->SetCollisionResponseToAllChannels(ECR_Ignore);

	ShellProc->SetWorldTransform(ShellMesh->GetComponentTransform());
	ApplyProcRenderDefaults(ShellProc);
	ApplyProcMaterialsFromStatic(ShellProc, ShellMesh);

	ShellProcOtherHalf->SetWorldTransform(ShellMesh->GetComponentTransform());
	ShellProcOtherHalf->ClearAllMeshSections();
	ShellProcOtherHalf->ClearCollisionConvexMeshes();
	ApplyProcRenderDefaults(ShellProcOtherHalf);
	ApplyProcMaterialsFromStatic(ShellProcOtherHalf, ShellMesh);

	const FVector PlanePos = Context.HitLocation;
	const FVector PlaneNormal = Context.SliceNormal.GetSafeNormal();

	UProceduralMeshComponent* SpawnedOtherHalf = nullptr;

	UKismetProceduralMeshLibrary::SliceProceduralMesh(
		ShellProc,
		PlanePos,
		PlaneNormal,
		true,
		SpawnedOtherHalf,
		bFillSliceCaps ? EProcMeshSliceCapOption::CreateNewSectionForCap : EProcMeshSliceCapOption::NoCap,
		bFillSliceCaps ? CapMaterial.Get() : nullptr
	);

	if (SpawnedOtherHalf)
	{
		CopyProcMeshSections(SpawnedOtherHalf, ShellProcOtherHalf);

		ApplyProcMaterialsFromStatic(ShellProcOtherHalf, ShellMesh);
		ApplyCapMaterialToLastSection(ShellProcOtherHalf);

		SpawnedOtherHalf->SetSimulatePhysics(false);
		SpawnedOtherHalf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SpawnedOtherHalf->DestroyComponent();
	}

	ApplyProcMaterialsFromStatic(ShellProc, ShellMesh);
	ApplyCapMaterialToLastSection(ShellProc);

	BuildSimpleConvexCollision(ShellProc);
	DisableBladeTraceOnProc(ShellProc);

	BuildSimpleConvexCollision(ShellProcOtherHalf);
	DisableBladeTraceOnProc(ShellProcOtherHalf);

	EnablePhysicsProper(ShellProc);
	EnablePhysicsProper(ShellProcOtherHalf);

	RearmProcPhysicsNextTick();

	if (FractureImpulseStrength > 0.0f)
	{
		const FVector N = PlaneNormal.IsNearlyZero() ? FVector::UpVector : PlaneNormal;
		const FVector Impulse = N * FractureImpulseStrength;

		if (ShellProc && ShellProc->IsSimulatingPhysics())
		{
			ShellProc->AddImpulseAtLocation(Impulse, PlanePos);
		}
		if (ShellProcOtherHalf && ShellProcOtherHalf->IsSimulatingPhysics())
		{
			ShellProcOtherHalf->AddImpulseAtLocation(-Impulse, PlanePos);
		}
	}
}

void AShellCoreSliceTarget::StartDebrisShrink()
{
	auto StopPhysicsSafely = [this](UProceduralMeshComponent* Proc, FVector& OutScale)
		{
			if (!Proc) return;

			Proc->SetSimulatePhysics(false);
			Proc->SetEnableGravity(false);

			Proc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Proc->SetCollisionResponseToAllChannels(ECR_Ignore);

			Proc->RecreatePhysicsState();

			OutScale = Proc->GetComponentScale();
		};

	StopPhysicsSafely(ShellProc, ShellProcInitialScale);
	StopPhysicsSafely(ShellProcOtherHalf, ShellProcOtherInitialScale);

	bShrinking = true;
	ShrinkT = 0.0f;
	ShrinkDelayRemaining = FMath::Max(0.0f, DebrisShrinkDelay);

	SetActorTickEnabled(true);
}
