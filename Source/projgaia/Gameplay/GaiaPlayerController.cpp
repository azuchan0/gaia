// Projet GAIA - Gameplay : implementation des controles.
#include "Gameplay/GaiaPlayerController.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "World/GaiaWorldGenerator.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Fauna/GaiaCreature.h"
#include "Flora/GaiaPlant.h"
#include "Gameplay/GaiaExhibitionCamera.h"
#include "Gameplay/GaiaGameMode.h"
#include "Gameplay/GaiaPlayerCreature.h"
#include "InputAction.h"
#include "InputMappingContext.h"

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
	if (!ZoomAction) { ZoomAction = MakeAction(TEXT("IA_Zoom"), EInputActionValueType::Axis1D); }
	if (!StopAction) { StopAction = MakeAction(TEXT("IA_Stop"), EInputActionValueType::Boolean); }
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
		MappingContext->MapKey(CommandAction, EKeys::RightMouseButton);
		MappingContext->MapKey(ZoomAction, EKeys::MouseWheelAxis);
		MappingContext->MapKey(StopAction, EKeys::S);
		MappingContext->MapKey(ChooseMutationActions[0], EKeys::One);
		MappingContext->MapKey(ChooseMutationActions[1], EKeys::Two);
		MappingContext->MapKey(ChooseMutationActions[2], EKeys::Three);
		MappingContext->MapKey(ChooseMutationActions[0], EKeys::NumPadOne);
		MappingContext->MapKey(ChooseMutationActions[1], EKeys::NumPadTwo);
		MappingContext->MapKey(ChooseMutationActions[2], EKeys::NumPadThree);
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
	Input->BindAction(CommandAction, ETriggerEvent::Triggered, this, &AGaiaPlayerController::OnCommand); // maintenu = suivi du curseur
	Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &AGaiaPlayerController::OnZoom);
	Input->BindAction(StopAction, ETriggerEvent::Started, this, &AGaiaPlayerController::OnStop);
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
	if (bExhibitionMode && ExhibitionCamera)
	{
		SetViewTarget(ExhibitionCamera); // on reste en exposition apres une reapparition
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

void AGaiaPlayerController::OnCommand()
{
	AGaiaPlayerCreature* Creature = GetPlayerCreature();
	const float Now = GetWorld()->GetTimeSeconds();
	if (bExhibitionMode || !Creature || Creature->IsDead() || Now - LastCommandTime < 0.12f)
	{
		return;
	}
	LastCommandTime = Now;

	// Creatures et plantes sont cliquables par leur collision ; le sol, par intersection avec le relief genere.
	FHitResult Hit;
	const bool bHitSomething = GetHitResultUnderCursor(ECC_Visibility, false, Hit);
	AActor* HitActor = bHitSomething ? Hit.GetActor() : nullptr;
	if (!Cast<AGaiaCreature>(HitActor) && !Cast<AGaiaPlant>(HitActor))
	{
		FVector Origin, Direction, Ground;
		const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
		AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
		if (!Gen || !DeprojectMousePositionToWorld(Origin, Direction) || !Gen->RaycastGround(Origin, Direction, Ground))
		{
			return;
		}
		Hit.ImpactPoint = Ground;
		HitActor = nullptr;
	}

	// Action contextuelle selon ce qui est sous le curseur.
	if (AGaiaCreature* Other = Cast<AGaiaCreature>(HitActor))
	{
		if (Other != Creature && !Other->IsDead())
		{
			Creature->CommandInteract(Other); // attaquer
			return;
		}
	}
	if (AGaiaPlant* Plant = Cast<AGaiaPlant>(HitActor))
	{
		Creature->CommandInteract(Plant); // manger
		return;
	}
	Creature->CommandMoveTo(Hit.ImpactPoint);
	if (Now - LastClickTime > 0.3f)
	{
		LastClickLocation = Hit.ImpactPoint;
		LastClickTime = Now;
	}
}

void AGaiaPlayerController::OnZoom(const FInputActionValue& Value)
{
	if (AGaiaPlayerCreature* Creature = GetPlayerCreature())
	{
		Creature->Zoom(Value.Get<float>());
	}
}

void AGaiaPlayerController::OnStop()
{
	if (AGaiaPlayerCreature* Creature = GetPlayerCreature())
	{
		Creature->StopCommand();
	}
}

void AGaiaPlayerController::OnChoose1() { if (AGaiaPlayerCreature* C = GetPlayerCreature()) { C->ChooseMutation(0); } }
void AGaiaPlayerController::OnChoose2() { if (AGaiaPlayerCreature* C = GetPlayerCreature()) { C->ChooseMutation(1); } }
void AGaiaPlayerController::OnChoose3() { if (AGaiaPlayerCreature* C = GetPlayerCreature()) { C->ChooseMutation(2); } }

void AGaiaPlayerController::SetExhibitionMode(bool bEnabled)
{
	bExhibitionMode = bEnabled;
	if (bExhibitionMode)
	{
		if (!ExhibitionCamera)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Start = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() : FVector(0, 0, 5000);
			ExhibitionCamera = GetWorld()->SpawnActor<AGaiaExhibitionCamera>(Start, FRotator::ZeroRotator, Params);
		}
		SetViewTargetWithBlend(ExhibitionCamera, 1.5f, VTBlend_Cubic);
	}
	else if (GetPawn())
	{
		SetViewTargetWithBlend(GetPawn(), 1.f, VTBlend_Cubic);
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
	bShowHelp = !bShowHelp;
}
