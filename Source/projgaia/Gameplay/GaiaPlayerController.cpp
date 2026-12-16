// Projet GAIA - Gameplay : implementation des controles.
#include "Gameplay/GaiaPlayerController.h"

#include "Core/GaiaEcosystemSubsystem.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Fauna/GaiaCreature.h"
#include "Fauna/GaiaCreatureAIController.h"
#include "Flora/GaiaPlant.h"
#include "GameFramework/WorldSettings.h"
#include "Gameplay/GaiaExhibitionCamera.h"
#include "Gameplay/GaiaGameMode.h"
#include "Gameplay/GaiaHUD.h"
#include "Gameplay/GaiaPlayerCreature.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "World/GaiaWorldGenerator.h"

AGaiaPlayerController::AGaiaPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
	bEnableClickEvents = true;
}

void AGaiaPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	CreateDefaultInputAssets();
	RegisterMappingContext();
}

void AGaiaPlayerController::RegisterMappingContext()
{
	// Peut etre appele avant ou apres BeginPlay selon l'ordre d'initialisation : on reste idempotent.
	if (!MappingContext || !GetLocalPlayer())
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (!Subsystem->HasMappingContext(MappingContext))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

void AGaiaPlayerController::CreateDefaultInputAssets()
{
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};

	if (!CommandAction) { CommandAction = MakeAction(TEXT("IA_Command"), EInputActionValueType::Boolean); }
	if (!QuickAction) { QuickAction = MakeAction(TEXT("IA_Quick"), EInputActionValueType::Boolean); }
	if (!ZoomAction) { ZoomAction = MakeAction(TEXT("IA_Zoom"), EInputActionValueType::Axis1D); }
	if (!StopAction) { StopAction = MakeAction(TEXT("IA_Stop"), EInputActionValueType::Boolean); }
	if (!CancelAction) { CancelAction = MakeAction(TEXT("IA_Cancel"), EInputActionValueType::Boolean); }
	if (!SpeedUpAction) { SpeedUpAction = MakeAction(TEXT("IA_SpeedUp"), EInputActionValueType::Boolean); }
	if (!SpeedDownAction) { SpeedDownAction = MakeAction(TEXT("IA_SpeedDown"), EInputActionValueType::Boolean); }
	if (!ExhibitionAction) { ExhibitionAction = MakeAction(TEXT("IA_Exhibition"), EInputActionValueType::Boolean); }
	if (!NextWorldAction) { NextWorldAction = MakeAction(TEXT("IA_NextWorld"), EInputActionValueType::Boolean); }
	if (!ExportAction) { ExportAction = MakeAction(TEXT("IA_Export"), EInputActionValueType::Boolean); }
	if (!HelpAction) { HelpAction = MakeAction(TEXT("IA_Help"), EInputActionValueType::Boolean); }
	while (ChooseMutationActions.Num() < 3)
	{
		ChooseMutationActions.Add(MakeAction(*FString::Printf(TEXT("IA_Choose%d"), ChooseMutationActions.Num() + 1), EInputActionValueType::Boolean));
	}

	if (!MappingContext)
	{
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_GaiaRuntime"));
		MappingContext->MapKey(CommandAction, EKeys::LeftMouseButton);
		MappingContext->MapKey(QuickAction, EKeys::RightMouseButton);
		MappingContext->MapKey(ZoomAction, EKeys::MouseWheelAxis);
		MappingContext->MapKey(StopAction, EKeys::S);
		MappingContext->MapKey(CancelAction, EKeys::Escape);
		MappingContext->MapKey(SpeedUpAction, EKeys::Add);
		MappingContext->MapKey(SpeedUpAction, EKeys::PageUp);
		MappingContext->MapKey(SpeedDownAction, EKeys::Subtract);
		MappingContext->MapKey(SpeedDownAction, EKeys::PageDown);
		MappingContext->MapKey(ChooseMutationActions[0], EKeys::One);
		MappingContext->MapKey(ChooseMutationActions[1], EKeys::Two);
		MappingContext->MapKey(ChooseMutationActions[2], EKeys::Three);
		MappingContext->MapKey(ChooseMutationActions[0], EKeys::NumPadOne);
		MappingContext->MapKey(ChooseMutationActions[1], EKeys::NumPadTwo);
		MappingContext->MapKey(ChooseMutationActions[2], EKeys::NumPadThree);
		// Clavier AZERTY : les touches 1 / 2 / 3 sans Maj sont & / e accent / guillemet.
		MappingContext->MapKey(ChooseMutationActions[0], EKeys::Ampersand);
		MappingContext->MapKey(ChooseMutationActions[1], EKeys::E_AccentAigu);
		MappingContext->MapKey(ChooseMutationActions[2], EKeys::Quote);
		MappingContext->MapKey(ExhibitionAction, EKeys::Tab);
		MappingContext->MapKey(NextWorldAction, EKeys::G);
		MappingContext->MapKey(ExportAction, EKeys::P);
		MappingContext->MapKey(HelpAction, EKeys::H);
	}
}

void AGaiaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	CreateDefaultInputAssets();
	RegisterMappingContext();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogTemp, Error, TEXT("[GAIA] Enhanced Input requis (Project Settings > Input > Default Input Component Class)."));
		return;
	}
	Input->BindAction(CommandAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnSelectPressed);
	Input->BindAction(CommandAction, ETriggerEvent::Triggered, this, &AGaiaPlayerController::OnSelectHeld); // maintenu = suivi du curseur
	Input->BindAction(CommandAction, ETriggerEvent::Completed, this, &AGaiaPlayerController::OnSelectReleased);
	Input->BindAction(QuickAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnQuickAction);
	Input->BindAction(QuickAction, ETriggerEvent::Triggered, this, &AGaiaPlayerController::OnSelectHeld);
	Input->BindAction(QuickAction, ETriggerEvent::Completed, this, &AGaiaPlayerController::OnSelectReleased);
	Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &AGaiaPlayerController::OnZoom);
	Input->BindAction(StopAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnStop);
	Input->BindAction(CancelAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnCancel);
	Input->BindAction(SpeedUpAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnSpeedUp);
	Input->BindAction(SpeedDownAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnSpeedDown);
	Input->BindAction(ChooseMutationActions[0], ETriggerEvent::Started, this, &AGaiaPlayerController::OnChoose1);
	Input->BindAction(ChooseMutationActions[1], ETriggerEvent::Started, this, &AGaiaPlayerController::OnChoose2);
	Input->BindAction(ChooseMutationActions[2], ETriggerEvent::Started, this, &AGaiaPlayerController::OnChoose3);
	Input->BindAction(ExhibitionAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnToggleExhibition);
	Input->BindAction(NextWorldAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnNextWorld);
	Input->BindAction(ExportAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnExport);
	Input->BindAction(HelpAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnToggleHelp);
}

void AGaiaPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	Objective = EGaiaObjective::None;
	ObjectiveTarget.Reset();
	if (bExhibitionMode && ExhibitionCamera)
	{
		SetViewTarget(ExhibitionCamera); // on reste en mode automatique apres une reapparition
	}
}

AGaiaPlayerCreature* AGaiaPlayerController::GetPlayerCreature() const
{
	return Cast<AGaiaPlayerCreature>(GetPawn());
}

float AGaiaPlayerController::GetTimeSinceLastClick() const
{
	return GetWorld()->GetTimeSeconds() - LastClickTime;
}

// ------------------------------------------------------------------------------------------------
// Survol et selection
// ------------------------------------------------------------------------------------------------

AActor* AGaiaPlayerController::PickActorUnderCursor() const
{
	const AGaiaPlayerCreature* Self = GetPlayerCreature();
	auto IsPickable = [Self](const AActor* A)
	{
		if (const AGaiaCreature* C = Cast<AGaiaCreature>(A)) { return C != Self && !C->IsDead(); }
		return Cast<AGaiaPlant>(A) != nullptr;
	};

	FHitResult Hit;
	if (GetHitResultUnderCursor(ECC_Visibility, false, Hit) && IsPickable(Hit.GetActor()))
	{
		return Hit.GetActor();
	}

	// Tolerance a l'ecran : la cible la plus proche du curseur dans un petit rayon (creatures prioritaires).
	float MX, MY;
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco || !GetMousePosition(MX, MY))
	{
		return nullptr;
	}
	const FVector2D Mouse(MX, MY);
	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	auto Consider = [&](AActor* A, float Radius, float Height)
	{
		FVector2D Screen;
		if (A && IsPickable(A) && ProjectWorldLocationToScreen(A->GetActorLocation() + FVector(0.f, 0.f, Height), Screen))
		{
			const float D = FVector2D::Distance(Screen, Mouse);
			if (D < Radius && D < BestScore) { BestScore = D; Best = A; }
		}
	};
	for (const TWeakObjectPtr<AGaiaCreature>& C : Eco->GetCreatures()) { Consider(C.Get(), 48.f, 40.f); }
	if (!Best)
	{
		for (const TWeakObjectPtr<AGaiaPlant>& P : Eco->GetPlants()) { Consider(P.Get(), 36.f, 80.f); }
	}
	return Best;
}

bool AGaiaPlayerController::TraceGroundUnderCursor(FVector& OutGround) const
{
	FVector Origin, Direction;
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	return Gen && DeprojectMousePositionToWorld(Origin, Direction) && Gen->RaycastGround(Origin, Direction, OutGround);
}

void AGaiaPlayerController::ClearSelection()
{
	SelectedActor.Reset();
	if (bExhibitionMode && ExhibitionCamera)
	{
		ExhibitionCamera->SetFocus(nullptr);
	}
}

// ------------------------------------------------------------------------------------------------
// Objectifs
// ------------------------------------------------------------------------------------------------

void AGaiaPlayerController::SetObjective(EGaiaObjective NewObjective, AActor* Target, FVector Location)
{
	AGaiaPlayerCreature* Creature = GetPlayerCreature();
	if (!Creature || Creature->IsDead() || bExhibitionMode)
	{
		return;
	}
	Objective = NewObjective;
	ObjectiveTarget = Target;
	ObjectiveLocation = Location;
	ObjectiveAccumulator = 1000.f; // mise a jour immediate

	switch (NewObjective)
	{
	case EGaiaObjective::MoveTo:
		Creature->CommandMoveTo(Location);
		LastClickLocation = Location;
		LastClickTime = GetWorld()->GetTimeSeconds();
		break;
	case EGaiaObjective::Attack:
	case EGaiaObjective::Eat:
		Creature->CommandInteract(Target);
		break;
	case EGaiaObjective::None:
		Creature->StopCommand();
		break;
	default:
		break; // Suivre / Fuir : mis a jour en continu par UpdateObjective
	}
}

void AGaiaPlayerController::UpdateObjective(float DeltaTime)
{
	AGaiaPlayerCreature* Creature = GetPlayerCreature();
	if (!Creature || Creature->IsDead())
	{
		Objective = EGaiaObjective::None;
		return;
	}
	AActor* Target = ObjectiveTarget.Get();
	const AGaiaCreature* TargetCreature = Cast<AGaiaCreature>(Target);
	const bool bTargetGone = !Target || (TargetCreature && TargetCreature->IsDead());

	ObjectiveAccumulator += DeltaTime;
	switch (Objective)
	{
	case EGaiaObjective::MoveTo:
		if (Creature->GetCommand() != EGaiaCommand::MoveTo) { Objective = EGaiaObjective::None; }
		break;
	case EGaiaObjective::Attack:
	case EGaiaObjective::Eat:
		// Termine : cible morte / mangee, ou ordre interrompu par la creature elle-meme.
		if (bTargetGone || Creature->GetCommandTarget() != Target) { Objective = EGaiaObjective::None; }
		break;
	case EGaiaObjective::Follow:
		if (bTargetGone) { Objective = EGaiaObjective::None; Creature->StopCommand(); break; }
		if (ObjectiveAccumulator > 0.3f)
		{
			ObjectiveAccumulator = 0.f;
			if (FVector::Dist2D(Creature->GetActorLocation(), Target->GetActorLocation()) > 450.f)
			{
				Creature->CommandMoveTo(Target->GetActorLocation());
			}
			else
			{
				Creature->StopCommand();
			}
		}
		break;
	case EGaiaObjective::Flee:
		if (bTargetGone) { Objective = EGaiaObjective::None; Creature->StopCommand(); break; }
		if (ObjectiveAccumulator > 0.25f)
		{
			ObjectiveAccumulator = 0.f;
			const FVector Away = (Creature->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
			if (FVector::Dist2D(Creature->GetActorLocation(), Target->GetActorLocation()) > 3200.f)
			{
				Objective = EGaiaObjective::None; // hors de danger
				Creature->StopCommand();
			}
			else
			{
				Creature->CommandSteer(Away, 1.1f);
			}
		}
		break;
	default:
		break;
	}
}

void AGaiaPlayerController::UpdateAutoPilot(float DeltaTime)
{
	AGaiaPlayerCreature* Creature = GetPlayerCreature();
	if (!Creature || Creature->IsDead())
	{
		return;
	}
	if (!AutoPilot)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AutoPilot = GetWorld()->SpawnActor<AGaiaCreatureAIController>(Params);
		if (!AutoPilot) { return; }
		AutoPilot->InitBrain();
	}
	AutoPilotAccumulator += DeltaTime;
	if (AutoPilotAccumulator >= AutoPilot->ThinkInterval)
	{
		AutoPilotAccumulator = 0.f;
		AutoPilot->ThinkFor(Creature);
	}
	// Mutations choisies seules (comme les PNJ), apres un court instant pour que le choix soit visible.
	if (Creature->PendingChoices.Num() > 0)
	{
		AutoMutationDelay += DeltaTime;
		if (AutoMutationDelay > 1.5f)
		{
			AutoMutationDelay = 0.f;
			Creature->ChooseMutation(FMath::RandRange(0, Creature->PendingChoices.Num() - 1));
		}
	}
}

void AGaiaPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	AActor* Hovered = PickActorUnderCursor();
	if (const AGaiaHUD* GaiaHUD = Cast<AGaiaHUD>(GetHUD()))
	{
		float MX, MY;
		FName Button;
		if (GetMousePosition(MX, MY) && GaiaHUD->HitTestButton(FVector2D(MX, MY), Button))
		{
			Hovered = nullptr; // le curseur est sur l'interface
		}
	}
	HoveredActor = Hovered;

	// L'aide s'efface d'elle-meme apres les premieres secondes (H pour la rappeler).
	if (bShowHelp && !bHelpToggled && GetWorld()->GetRealTimeSeconds() > 30.f)
	{
		bShowHelp = false;
	}

	// Une selection morte ou disparue est oubliee.
	if (const AGaiaCreature* Sel = Cast<AGaiaCreature>(SelectedActor.Get()))
	{
		if (Sel->IsDead()) { SelectedActor.Reset(); }
	}

	if (bExhibitionMode)
	{
		UpdateAutoPilot(DeltaTime);
	}
	else
	{
		UpdateObjective(DeltaTime);
	}
}

// ------------------------------------------------------------------------------------------------
// Clics
// ------------------------------------------------------------------------------------------------

void AGaiaPlayerController::OnSelectPressed()
{
	PressTime = GetWorld()->GetRealTimeSeconds();
	bDragMoving = false;

	float MX, MY;
	if (!GetMousePosition(MX, MY))
	{
		return;
	}
	if (const AGaiaHUD* GaiaHUD = Cast<AGaiaHUD>(GetHUD()))
	{
		FName Button;
		if (GaiaHUD->HitTestButton(FVector2D(MX, MY), Button))
		{
			HandleHudButton(Button);
			return;
		}
	}

	AActor* Target = PickActorUnderCursor();
	if (bExhibitionMode)
	{
		// Mode auto : cliquer une creature la fait suivre par la camera ; cliquer le sol rend la main au realisateur.
		SelectedActor = Target;
		if (ExhibitionCamera)
		{
			ExhibitionCamera->SetFocus(Cast<AGaiaCreature>(Target));
		}
		return;
	}

	const AGaiaPlayerCreature* Creature = GetPlayerCreature();
	if (!Creature || Creature->IsDead())
	{
		return;
	}
	if (Target)
	{
		SelectedActor = Target; // ouvre la fiche et le selecteur d'objectif
		return;
	}
	FVector Ground;
	if (TraceGroundUnderCursor(Ground))
	{
		SelectedActor.Reset();
		SetObjective(EGaiaObjective::MoveTo, nullptr, Ground);
		bDragMoving = true;
	}
}

void AGaiaPlayerController::OnSelectHeld()
{
	// Bouton maintenu sur le sol : la creature suit le curseur.
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (!bDragMoving || bExhibitionMode || Now - PressTime < 0.2f || Now - LastCommandTime < 0.12f)
	{
		return;
	}
	LastCommandTime = Now;
	FVector Ground;
	if (TraceGroundUnderCursor(Ground))
	{
		SetObjective(EGaiaObjective::MoveTo, nullptr, Ground);
	}
}

void AGaiaPlayerController::OnSelectReleased()
{
	bDragMoving = false;
}

void AGaiaPlayerController::OnQuickAction()
{
	PressTime = GetWorld()->GetRealTimeSeconds();
	bDragMoving = false;
	const AGaiaPlayerCreature* Creature = GetPlayerCreature();
	if (bExhibitionMode || !Creature || Creature->IsDead())
	{
		return;
	}
	AActor* Target = PickActorUnderCursor();
	if (Cast<AGaiaCreature>(Target))
	{
		SelectedActor = Target;
		SetObjective(EGaiaObjective::Attack, Target, Target->GetActorLocation());
	}
	else if (Cast<AGaiaPlant>(Target))
	{
		SelectedActor = Target;
		SetObjective(EGaiaObjective::Eat, Target, Target->GetActorLocation());
	}
	else
	{
		FVector Ground;
		if (TraceGroundUnderCursor(Ground))
		{
			SetObjective(EGaiaObjective::MoveTo, nullptr, Ground);
			bDragMoving = true;
		}
	}
}

void AGaiaPlayerController::HandleHudButton(FName ButtonId)
{
	const FString Id = ButtonId.ToString();
	AActor* Selected = SelectedActor.Get();
	const FVector SelectedLocation = Selected ? Selected->GetActorLocation() : FVector::ZeroVector;

	if (Id == TEXT("Mode.Play")) { SetExhibitionMode(false); }
	else if (Id == TEXT("Mode.Auto")) { SetExhibitionMode(true); }
	else if (Id.StartsWith(TEXT("Speed."))) { SetTimeSpeedIndex(FCString::Atoi(*Id.RightChop(6))); }
	else if (Id == TEXT("Help")) { OnToggleHelp(); }
	else if (Id.StartsWith(TEXT("Mut.")))
	{
		if (AGaiaPlayerCreature* Creature = GetPlayerCreature()) { Creature->ChooseMutation(FCString::Atoi(*Id.RightChop(4))); }
	}
	else if (Id == TEXT("Obj.Attack") && Selected) { SetObjective(EGaiaObjective::Attack, Selected, SelectedLocation); }
	else if (Id == TEXT("Obj.Eat") && Selected) { SetObjective(EGaiaObjective::Eat, Selected, SelectedLocation); }
	else if (Id == TEXT("Obj.Follow") && Selected) { SetObjective(EGaiaObjective::Follow, Selected, SelectedLocation); }
	else if (Id == TEXT("Obj.Flee") && Selected) { SetObjective(EGaiaObjective::Flee, Selected, SelectedLocation); }
	else if (Id == TEXT("Obj.Go") && Selected) { SetObjective(EGaiaObjective::MoveTo, nullptr, SelectedLocation); }
	else if (Id == TEXT("Obj.Stop")) { SetObjective(EGaiaObjective::None, nullptr, FVector::ZeroVector); }
	else if (Id == TEXT("Obj.Close")) { ClearSelection(); }
	else if (Id == TEXT("Obj.Watch") && ExhibitionCamera) { ExhibitionCamera->SetFocus(Cast<AGaiaCreature>(Selected)); }
	else if (Id == TEXT("Cam.Next") && ExhibitionCamera) { SelectedActor.Reset(); ExhibitionCamera->NextShot(); }
	else if (Id == TEXT("Cam.Player") && ExhibitionCamera)
	{
		SelectedActor = GetPlayerCreature();
		ExhibitionCamera->SetFocus(GetPlayerCreature());
	}
}

// ------------------------------------------------------------------------------------------------
// Autres commandes
// ------------------------------------------------------------------------------------------------

void AGaiaPlayerController::OnZoom(const FInputActionValue& Value)
{
	const float Delta = Value.Get<float>();
	if (bExhibitionMode)
	{
		if (ExhibitionCamera) { ExhibitionCamera->AddZoom(Delta); }
	}
	else if (AGaiaPlayerCreature* Creature = GetPlayerCreature())
	{
		Creature->Zoom(Delta);
	}
}

void AGaiaPlayerController::OnStop()
{
	SetObjective(EGaiaObjective::None, nullptr, FVector::ZeroVector);
}

void AGaiaPlayerController::OnCancel()
{
	if (SelectedActor.IsValid())
	{
		ClearSelection();
	}
	else if (!bExhibitionMode)
	{
		SetObjective(EGaiaObjective::None, nullptr, FVector::ZeroVector);
	}
}

void AGaiaPlayerController::SetTimeSpeedIndex(int32 Index)
{
	TimeSpeedIndex = FMath::Clamp(Index, 0, FMath::Max(0, TimeSpeeds.Num() - 1));
	GetWorldSettings()->SetTimeDilation(GetTimeSpeed());
}

void AGaiaPlayerController::OnSpeedUp() { SetTimeSpeedIndex(TimeSpeedIndex + 1); }
void AGaiaPlayerController::OnSpeedDown() { SetTimeSpeedIndex(TimeSpeedIndex - 1); }

void AGaiaPlayerController::OnChoose1() { if (AGaiaPlayerCreature* C = GetPlayerCreature()) { C->ChooseMutation(0); } }
void AGaiaPlayerController::OnChoose2() { if (AGaiaPlayerCreature* C = GetPlayerCreature()) { C->ChooseMutation(1); } }
void AGaiaPlayerController::OnChoose3() { if (AGaiaPlayerCreature* C = GetPlayerCreature()) { C->ChooseMutation(2); } }

void AGaiaPlayerController::SetExhibitionMode(bool bEnabled)
{
	if (bEnabled == bExhibitionMode)
	{
		return;
	}
	bExhibitionMode = bEnabled;
	SelectedActor.Reset();
	Objective = EGaiaObjective::None;
	if (bExhibitionMode)
	{
		if (!ExhibitionCamera)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Start = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() : FVector(0, 0, 5000);
			const FRotator StartRot = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
			ExhibitionCamera = GetWorld()->SpawnActor<AGaiaExhibitionCamera>(Start, StartRot, Params);
		}
		SetViewTargetWithBlend(ExhibitionCamera, 1.5f, VTBlend_Cubic);
	}
	else
	{
		if (AGaiaPlayerCreature* Creature = GetPlayerCreature())
		{
			Creature->StopCommand(); // le joueur reprend la main
			SetViewTargetWithBlend(Creature, 1.f, VTBlend_Cubic);
		}
	}
}

void AGaiaPlayerController::OnToggleExhibition()
{
	SetExhibitionMode(!bExhibitionMode);
}

void AGaiaPlayerController::OnNextWorld()
{
	if (AGaiaGameMode* GM = GetWorld()->GetAuthGameMode<AGaiaGameMode>())
	{
		SelectedActor.Reset();
		Objective = EGaiaObjective::None;
		GM->CycleWorldPreset();
	}
}

void AGaiaPlayerController::OnExport()
{
	if (AGaiaGameMode* GM = GetWorld()->GetAuthGameMode<AGaiaGameMode>())
	{
		GM->ExportAll();
	}
}

void AGaiaPlayerController::OnToggleHelp()
{
	bHelpToggled = true;
	bShowHelp = !bShowHelp;
}
