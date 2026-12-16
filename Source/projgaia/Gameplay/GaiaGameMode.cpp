// Projet GAIA - Gameplay : implementation du GameMode.
#include "Gameplay/GaiaGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/GaiaDefaults.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/PostProcessVolume.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "EngineUtils.h"
#include "Fauna/GaiaEvolutionManager.h"
#include "Flora/GaiaFloraManager.h"
#include "Gameplay/GaiaHUD.h"
#include "Gameplay/GaiaPlayerController.h"
#include "Gameplay/GaiaPlayerCreature.h"
#include "TimerManager.h"
#include "GameFramework/HUD.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Core/GaiaExport.h"
#include "GameFramework/WorldSettings.h"
#include "World/GaiaWorldGenerator.h"

AGaiaGameMode::AGaiaGameMode()
{
	DefaultPawnClass = AGaiaPlayerCreature::StaticClass();
	PlayerControllerClass = AGaiaPlayerController::StaticClass();
	HUDClass = AGaiaHUD::StaticClass();

	WorldGeneratorClass = AGaiaWorldGenerator::StaticClass();
	FloraManagerClass = AGaiaFloraManager::StaticClass();
	EvolutionManagerClass = AGaiaEvolutionManager::StaticClass();

	MutationPool = UGaiaDefaults::MakeDefaultMutations();
}

// ------------------------------------------------------------------------------------------------
// Demarrage
// ------------------------------------------------------------------------------------------------

void AGaiaGameMode::EnsureEnvironment()
{
	UWorld* World = GetWorld();
	if (!bSpawnEnvironmentIfMissing)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Exposition manuelle : couleurs de biomes lisibles quel que soit le reglage d'auto-exposition du projet.
	if (!TActorIterator<APostProcessVolume>(World))
	{
		if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			PPV->bUnbound = true;
			FPostProcessSettings& S = PPV->Settings;
			S.bOverride_AutoExposureMethod = true;
			S.AutoExposureMethod = AEM_Manual;
			S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
			S.AutoExposureApplyPhysicalCameraExposure = false;
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = ExposureBias;
			S.bOverride_VignetteIntensity = true;
			S.VignetteIntensity = 0.3f;
			// Etalonnage leger : couleurs un peu plus franches, ombres moins bouchees.
			S.bOverride_ColorSaturation = true;
			S.ColorSaturation = FVector4(1.08f, 1.08f, 1.08f, 1.f);
			S.bOverride_ColorContrast = true;
			S.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.f);
			S.bOverride_AmbientOcclusionIntensity = true;
			S.AmbientOcclusionIntensity = 0.6f;
			S.bOverride_BloomIntensity = true;
			S.BloomIntensity = 0.35f;
			// Pas de flou de mouvement : les cameras suivent des creatures en mouvement, le sol devenait flou.
			S.bOverride_MotionBlurAmount = true;
			S.MotionBlurAmount = 0.f;
		}
	}

	if (TActorIterator<ADirectionalLight>(World))
	{
		return;
	}

	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 10000), FRotator(-36.f, 128.f, 0.f), Params))
	{
		Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sun->GetLightComponent()->SetIntensity(9.f);
		Sun->GetLightComponent()->SetLightColor(FLinearColor(1.f, 0.95f, 0.86f)); // soleil legerement chaud
		if (UDirectionalLightComponent* SunComp = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			SunComp->SetAtmosphereSunLight(true);
		}
	}

	if (!TActorIterator<ASkyAtmosphere>(World))
	{
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	if (!TActorIterator<ASkyLight>(World))
	{
		const FTransform SkyTransform(FVector(0, 0, 5000));
		if (ASkyLight* Sky = World->SpawnActorDeferred<ASkyLight>(ASkyLight::StaticClass(), SkyTransform))
		{
			USkyLightComponent* SkyComp = Sky->GetLightComponent();
			SkyComp->SetMobility(EComponentMobility::Movable);
			SkyComp->bRealTimeCapture = true;
			Sky->FinishSpawning(SkyTransform);
		}
	}

	if (!TActorIterator<AExponentialHeightFog>(World))
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			// Brume legere et bleutee, seulement au loin : la carte reste nette vue de haut.
			UExponentialHeightFogComponent* FogComp = Fog->GetComponent();
			FogComp->SetFogDensity(0.0018f);
			FogComp->SetFogHeightFalloff(0.35f);
			FogComp->SetStartDistance(6000.f);
			FogComp->SetFogInscatteringColor(FLinearColor(0.32f, 0.45f, 0.62f));
		}
	}
}

void AGaiaGameMode::EnsureEcosystem()
{
	UWorld* World = GetWorld();
	UGaiaEcosystemSubsystem* Eco = World->GetSubsystem<UGaiaEcosystemSubsystem>();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 1) Monde : on reutilise celui du niveau s'il existe (et on respecte ses reglages).
	if (!WorldGenerator)
	{
		for (TActorIterator<AGaiaWorldGenerator> It(World); It; ++It)
		{
			WorldGenerator = *It;
			break;
		}
		if (!WorldGenerator)
		{
			WorldGenerator = World->SpawnActor<AGaiaWorldGenerator>(WorldGeneratorClass, FTransform::Identity, Params);
			WorldGenerator->Preset = StartPreset;
			WorldGenerator->Params.Seed = StartSeed != 0 ? StartSeed : FMath::RandRange(1, 999999);
		}
	}
	if (bCommandLineWorld)
	{
		// La ligne de commande l'emporte sur le generateur pose dans le niveau.
		bCommandLineWorld = false;
		WorldGenerator->SetPresetAndSeed(StartPreset, StartSeed != 0 ? StartSeed : FMath::RandRange(1, 999999));
	}
	else if (!WorldGenerator->IsGenerated())
	{
		WorldGenerator->Generate();
	}
	Eco->SetWorldGenerator(WorldGenerator);

	// 2) Flore et 3) Faune.
	if (!FloraManager)
	{
		for (TActorIterator<AGaiaFloraManager> It(World); It; ++It) { FloraManager = *It; break; }
		if (!FloraManager) { FloraManager = World->SpawnActor<AGaiaFloraManager>(FloraManagerClass, FTransform::Identity, Params); }
	}
	Eco->SetFloraManager(FloraManager);

	if (!EvolutionManager)
	{
		for (TActorIterator<AGaiaEvolutionManager> It(World); It; ++It) { EvolutionManager = *It; break; }
		if (!EvolutionManager) { EvolutionManager = World->SpawnActor<AGaiaEvolutionManager>(EvolutionManagerClass, FTransform::Identity, Params); }
	}
	Eco->SetEvolutionManager(EvolutionManager);
}

void AGaiaGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Avant la connexion du joueur : son point d'apparition doit etre cherche dans le monde demande.
	ApplyCommandLine();
}

void AGaiaGameMode::StartPlay()
{
	EnsureEnvironment();
	EnsureEcosystem();
	Super::StartPlay();
	StartLife();

	const TCHAR* Cmd = FCommandLine::Get();
	if (FParse::Param(Cmd, TEXT("GaiaExportPlantMeshes")))
	{
		FloraManager->ExportSpeciesMeshes();
	}
	float QuitAfter = 0.f;
	if (FParse::Value(Cmd, TEXT("GaiaQuitAfter="), QuitAfter) && QuitAfter > 0.f)
	{
		FTimerHandle QuitTimer;
		GetWorldTimerManager().SetTimer(QuitTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			ExportAll();
			UE_LOG(LogTemp, Log, TEXT("[GAIA] Fin de la session automatique."));
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				PC->ConsoleCommand(TEXT("quit"));
			}
		}), QuitAfter, false);
	}
	if (FParse::Value(Cmd, TEXT("GaiaCapture="), CaptureName))
	{
		float Interval = 20.f;
		FParse::Value(Cmd, TEXT("GaiaShotInterval="), Interval);
		GetWorldTimerManager().SetTimer(CaptureTimer, this, &AGaiaGameMode::TakeCaptureShot, FMath::Max(2.f, Interval), true, 6.f);
	}
}

void AGaiaGameMode::ApplyCommandLine()
{
	const TCHAR* Cmd = FCommandLine::Get();
	FString PresetName;
	if (FParse::Value(Cmd, TEXT("GaiaPreset="), PresetName))
	{
		if (const UEnum* Enum = StaticEnum<EGaiaWorldPreset>())
		{
			const int64 Value = Enum->GetValueByNameString(PresetName);
			if (Value != INDEX_NONE) { StartPreset = static_cast<EGaiaWorldPreset>(Value); bCommandLineWorld = true; }
		}
	}
	if (FParse::Value(Cmd, TEXT("GaiaSeed="), StartSeed)) { bCommandLineWorld = true; }
	FParse::Value(Cmd, TEXT("GaiaExposure="), ExposureBias);
	float TimeScale = 1.f;
	if (FParse::Value(Cmd, TEXT("GaiaTimeScale="), TimeScale) && TimeScale > 0.f)
	{
		GetWorldSettings()->SetTimeDilation(TimeScale);
	}
}

void AGaiaGameMode::TakeCaptureShot()
{
	// Alterne vue joueur (HUD complet) et camera d'exposition, puis capture apres le fondu de camera.
	AGaiaPlayerController* PC = Cast<AGaiaPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!PC)
	{
		return;
	}
	if (CaptureIndex == 0 && PC->IsHelpVisible())
	{
		PC->SetHelpVisible(false); // aide masquee pour des captures lisibles
	}
	const int32 Index = CaptureIndex++;
	const bool bExhibition = Index % 2 == 1;
	PC->SetExhibitionMode(bExhibition);
	if (PC->GetHUD())
	{
		PC->GetHUD()->bShowHUD = !bExhibition; // exposition : image propre pour le dossier
	}
	if (!bExhibition)
	{
		// Demonstration du systeme d'XP : la mutation choisie au tour precedent est greffee,
		// puis un niveau est gagne et les 3 cartes de mutation apparaissent sur la capture.
		if (AGaiaPlayerCreature* PlayerCreature = PC->GetPlayerCreature())
		{
			if (PlayerCreature->PendingChoices.Num() > 0)
			{
				PlayerCreature->ChooseMutation(FMath::RandRange(0, PlayerCreature->PendingChoices.Num() - 1));
			}
			PlayerCreature->GainXP(PlayerCreature->XPToNextLevel + 1.f);
		}
	}
	const float Delay = 2.5f; // temps du monde : le fondu de camera est lui aussi dilate
	FTimerHandle ShotTimer;
	GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateWeakLambda(this, [this, Index, bExhibition]()
	{
		const FString File = GaiaExport::GetExportRoot() / TEXT("Captures") / CaptureName /
			FString::Printf(TEXT("%03d_%s_t%.0f.png"), Index, bExhibition ? TEXT("exposition") : TEXT("joueur"), GetWorld()->GetTimeSeconds());
		FScreenshotRequest::RequestScreenshot(File, false, false);
	}), Delay, false);
}

void AGaiaGameMode::StartLife()
{
	if (bLifeStarted)
	{
		return;
	}
	bLifeStarted = true;
	const int32 Seed = WorldGenerator->Params.Seed;
	FloraManager->InitializeFromWorld(WorldGenerator, Seed + 1);
	EvolutionManager->InitializePopulation(Seed + 2);
}

FTransform AGaiaGameMode::FindPlayerSpawnTransform()
{
	EnsureEcosystem();
	FRandomStream Rng(WorldGenerator->Params.Seed + 3 + PlayerDeaths);
	FVector Location = WorldGenerator->GetWorldCenter();
	if (!WorldGenerator->FindRandomLocation(Rng, { EGaiaBiome::Grassland, EGaiaBiome::Forest, EGaiaBiome::Swamp }, Location))
	{
		WorldGenerator->FindRandomLocation(Rng, {}, Location);
	}
	Location.Z = WorldGenerator->GetGroundZ(Location) + 150.f;
	return FTransform(FRotator::ZeroRotator, Location);
}

APawn* AGaiaGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	// On ignore les PlayerStart : le joueur apparait sur une terre fertile du monde genere.
	return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, FindPlayerSpawnTransform());
}

// ------------------------------------------------------------------------------------------------
// Commandes globales
// ------------------------------------------------------------------------------------------------

void AGaiaGameMode::RegenerateWorld(EGaiaWorldPreset Preset, int32 Seed)
{
	EnsureEcosystem();
	EvolutionManager->ClearPopulation();
	FloraManager->ClearAll();

	WorldGenerator->SetPresetAndSeed(Preset, Seed);
	FloraManager->InitializeFromWorld(WorldGenerator, Seed + 1);
	EvolutionManager->InitializePopulation(Seed + 2);

	// Le joueur est replace sur une terre emergee du nouveau monde.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr)
		{
			Pawn->SetActorLocation(FindPlayerSpawnTransform().GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

void AGaiaGameMode::CycleWorldPreset()
{
	EnsureEcosystem();
	static const EGaiaWorldPreset Order[] = { EGaiaWorldPreset::Archipelago, EGaiaWorldPreset::Pangaea, EGaiaWorldPreset::AridHighlands, EGaiaWorldPreset::Wetlands };
	int32 Current = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Order); ++i)
	{
		if (Order[i] == WorldGenerator->Preset) { Current = i; }
	}
	RegenerateWorld(Order[(Current + 1) % UE_ARRAY_COUNT(Order)], FMath::RandRange(1, 999999));
}

void AGaiaGameMode::ExportAll()
{
	if (WorldGenerator) { WorldGenerator->ExportMaps(); }
	if (FloraManager) { FloraManager->ExportBiomassMap(); }
	if (EvolutionManager) { EvolutionManager->ExportFitnessCurve(); }
}

void AGaiaGameMode::NotifyPlayerCreatureDied(APlayerController* PC)
{
	++PlayerDeaths;
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->PushEvent(TEXT("Votre creature est morte : une nouvelle lignee emerge"), TEXT("Joueur"), 2);
	}
	TWeakObjectPtr<APlayerController> WeakPC = PC;
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakPC]()
	{
		if (APlayerController* Controller = WeakPC.Get())
		{
			Controller->UnPossess();
			RestartPlayer(Controller); // nouvelle lignee, niveau 1
		}
	}), FMath::Max(0.1f, PlayerRespawnDelay), false);
}
