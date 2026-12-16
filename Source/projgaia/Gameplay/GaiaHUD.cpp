// Projet GAIA - Gameplay : implementation du HUD.
#include "Gameplay/GaiaHUD.h"

#include "Camera/PlayerCameraManager.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fauna/GaiaCreature.h"
#include "Fauna/GaiaEvolutionManager.h"
#include "Flora/GaiaFloraManager.h"
#include "Gameplay/GaiaExhibitionCamera.h"
#include "Gameplay/GaiaGameMode.h"
#include "Gameplay/GaiaPlayerController.h"
#include "Gameplay/GaiaPlayerCreature.h"
#include "World/GaiaWorldGenerator.h"

namespace
{
	const FLinearColor PanelColor(0.f, 0.02f, 0.01f, 0.6f);
	const FLinearColor TitleColor(0.55f, 1.f, 0.6f);
	const FLinearColor TextColor(0.92f, 0.95f, 0.9f);
	const FLinearColor DimColor(0.6f, 0.65f, 0.6f);
}

void AGaiaHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const AGaiaPlayerController* PC = Cast<AGaiaPlayerController>(GetOwningPlayerController());
	const AGaiaPlayerCreature* Player = PC ? PC->GetPlayerCreature() : nullptr;
	const bool bExhibition = PC && PC->IsInExhibitionMode();

	DrawCreatureLabels(Player, bExhibition);

	if (bExhibition)
	{
		DrawExhibitionOverlay(PC);
		return;
	}

	DrawClickMarker(PC);
	if (Player && !Player->IsDead())
	{
		DrawPlayerPanel(Player);
		DrawMutationChoices(Player);
	}
	else
	{
		const FString Msg = TEXT("Votre lignee s'est eteinte... une nouvelle creature emerge.");
		float W, H;
		GetTextSize(Msg, W, H, GEngine->GetLargeFont());
		DrawText(Msg, FLinearColor(1.f, 0.4f, 0.3f), (Canvas->ClipX - W) * 0.5f, Canvas->ClipY * 0.4f, GEngine->GetLargeFont());
	}

	DrawEcosystemPanel(Canvas->ClipX - 470.f, 20.f);
	DrawFitnessGraph(Canvas->ClipX - 470.f, Canvas->ClipY - 270.f, 450.f, 220.f);
	if (PC && PC->IsHelpVisible())
	{
		DrawHelp();
	}
}

// ------------------------------------------------------------------------------------------------
// Outils
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawPanel(float X, float Y, float W, float H)
{
	DrawRect(PanelColor, X, Y, W, H);
	DrawRect(FLinearColor(0.3f, 0.8f, 0.4f, 0.8f), X, Y, W, 2.f);
}

void AGaiaHUD::DrawBar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X, Y, W, H);
	DrawRect(Color, X + 1.f, Y + 1.f, (W - 2.f) * FMath::Clamp(Ratio, 0.f, 1.f), H - 2.f);
	if (!Label.IsEmpty())
	{
		DrawText(Label, FLinearColor::White, X + 6.f, Y + 1.f, GEngine->GetSmallFont());
	}
}

FString AGaiaHUD::AbilityLetters(const AGaiaCreature* Creature)
{
	FString Out;
	for (const EGaiaAbility A : Creature->Abilities)
	{
		switch (A)
		{
		case EGaiaAbility::Spikes:			Out += TEXT("[Epines]"); break;
		case EGaiaAbility::Venom:			Out += TEXT("[Venin]"); break;
		case EGaiaAbility::Swim:			Out += TEXT("[Nage]"); break;
		case EGaiaAbility::Photosynthesis:	Out += TEXT("[Symbiose]"); break;
		case EGaiaAbility::Camouflage:		Out += TEXT("[Camo]"); break;
		case EGaiaAbility::Sprint:			Out += TEXT("[Sprint]"); break;
		default: break;
		}
	}
	return Out;
}

FString AGaiaHUD::StateLabel(const AGaiaCreature* Creature)
{
	switch (Creature->BehaviorState)
	{
	case EGaiaBehaviorState::Hunt:		return TEXT("! CHASSE");
	case EGaiaBehaviorState::Flee:		return TEXT("~ fuite");
	case EGaiaBehaviorState::Eat:		return TEXT("mange");
	case EGaiaBehaviorState::SeekFood:	return TEXT("cherche");
	case EGaiaBehaviorState::Wander:	return TEXT("troupeau");
	default:							return TEXT("");
	}
}

FLinearColor AGaiaHUD::SpeciesColor(FName SpeciesId)
{
	if (SpeciesId == TEXT("Paturon")) { return FLinearColor(0.3f, 1.f, 0.35f); }
	if (SpeciesId == TEXT("Croc")) { return FLinearColor(1.f, 0.25f, 0.2f); }
	if (SpeciesId == TEXT("Colosse")) { return FLinearColor(1.f, 0.6f, 0.1f); }
	const uint32 Hash = GetTypeHash(SpeciesId);
	return FLinearColor::MakeFromHSV8(static_cast<uint8>(Hash & 255), 200, 255);
}

// ------------------------------------------------------------------------------------------------
// Joueur
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawPlayerPanel(const AGaiaPlayerCreature* Player)
{
	const float X = 20.f, Y = 20.f, W = 340.f;
	DrawPanel(X, Y, W, 190.f);
	DrawText(FString::Printf(TEXT("VOTRE CREATURE  -  Niveau %d"), Player->Level), TitleColor, X + 10.f, Y + 8.f, GEngine->GetMediumFont());

	DrawBar(X + 10.f, Y + 38.f, W - 20.f, 18.f, Player->GetHealthRatio(), FLinearColor(0.85f, 0.15f, 0.1f),
		FString::Printf(TEXT("PV %.0f / %.0f"), Player->Health, Player->MaxHealth));
	DrawBar(X + 10.f, Y + 60.f, W - 20.f, 18.f, Player->GetEnergyRatio(), FLinearColor(0.95f, 0.75f, 0.1f),
		FString::Printf(TEXT("Energie %.0f / %.0f%s"), Player->Energy, Player->MaxEnergy, Player->Energy <= 0.f ? TEXT("  - FAMINE !") : TEXT("")));
	DrawBar(X + 10.f, Y + 82.f, W - 20.f, 18.f, Player->XP / FMath::Max(1.f, Player->XPToNextLevel), FLinearColor(0.3f, 0.6f, 1.f),
		FString::Printf(TEXT("XP %.0f / %.0f"), Player->XP, Player->XPToNextLevel));

	DrawText(FString::Printf(TEXT("Degats %.0f   Armure %.0f%%   Vitesse %.0f   Regen %.1f/s"),
		Player->Damage, Player->Armor * 100.f, Player->MoveSpeed, Player->Regen), TextColor, X + 10.f, Y + 106.f, GEngine->GetSmallFont());
	DrawText(FString::Printf(TEXT("Puissance %.1f   Proies %d   Nourriture %.0f"), Player->GetPowerRating(), Player->Kills, Player->FoodEaten),
		TextColor, X + 10.f, Y + 124.f, GEngine->GetSmallFont());

	FString MutationList;
	for (const FGaiaMutation& M : Player->Mutations)
	{
		MutationList += M.DisplayName.ToString() + TEXT("  ");
	}
	DrawText(MutationList.IsEmpty() ? TEXT("Mutations : aucune") : TEXT("Mutations : ") + MutationList, DimColor, X + 10.f, Y + 146.f, GEngine->GetSmallFont());
	DrawText(AbilityLetters(Player), FLinearColor(1.f, 0.8f, 0.3f), X + 10.f, Y + 164.f, GEngine->GetSmallFont());
}

void AGaiaHUD::DrawMutationChoices(const AGaiaPlayerCreature* Player)
{
	if (Player->PendingChoices.Num() == 0)
	{
		return;
	}
	const int32 N = Player->PendingChoices.Num();
	const float CardW = 260.f, CardH = 120.f, Gap = 20.f;
	const float TotalW = N * CardW + (N - 1) * Gap;
	const float X0 = (Canvas->ClipX - TotalW) * 0.5f;
	const float Y0 = Canvas->ClipY - CardH - 60.f;

	const FString Title = FString::Printf(TEXT("EVOLUTION !  Choisissez une mutation (touches 1 - %d)"), N);
	float TW, TH;
	GetTextSize(Title, TW, TH, GEngine->GetMediumFont());
	DrawText(Title, FLinearColor(1.f, 0.9f, 0.3f), (Canvas->ClipX - TW) * 0.5f, Y0 - 30.f, GEngine->GetMediumFont());

	for (int32 i = 0; i < N; ++i)
	{
		const FGaiaMutation& M = Player->PendingChoices[i];
		const float X = X0 + i * (CardW + Gap);
		DrawPanel(X, Y0, CardW, CardH);
		DrawRect(M.Color, X, Y0 + CardH - 6.f, CardW, 6.f);
		DrawText(FString::Printf(TEXT("[%d] %s"), i + 1, *M.DisplayName.ToString()), TitleColor, X + 10.f, Y0 + 10.f, GEngine->GetMediumFont());
		static const TCHAR* StyleNames[] = { TEXT("Offensive"), TEXT("Defensive"), TEXT("Mobilite"), TEXT("Symbiose") };
		static const TCHAR* SlotNames[] = { TEXT("Tete"), TEXT("Dos"), TEXT("Queue"), TEXT("Pattes"), TEXT("Corps") };
		DrawText(FString::Printf(TEXT("%s  -  %s"), StyleNames[static_cast<int32>(M.Style)], SlotNames[static_cast<int32>(M.Slot)]),
			DimColor, X + 10.f, Y0 + 40.f, GEngine->GetSmallFont());
		DrawText(M.Description.ToString(), TextColor, X + 10.f, Y0 + 62.f, GEngine->GetSmallFont());
	}
}

void AGaiaHUD::DrawClickMarker(const AGaiaPlayerController* PC)
{
	if (!PC || PC->GetTimeSinceLastClick() > 0.6f)
	{
		return;
	}
	const FVector Screen = Project(PC->GetLastClickLocation(), false);
	const float T = PC->GetTimeSinceLastClick() / 0.6f;
	const float R = FMath::Lerp(6.f, 22.f, T);
	const FLinearColor C(0.f, 0.9f, 1.f, 1.f - T);
	DrawLine(Screen.X - R, Screen.Y, Screen.X + R, Screen.Y, C, 2.f);
	DrawLine(Screen.X, Screen.Y - R * 0.6f, Screen.X, Screen.Y + R * 0.6f, C, 2.f);
}

// ------------------------------------------------------------------------------------------------
// Creatures
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawCreatureLabels(const AGaiaPlayerCreature* Player, bool bExhibition)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const APlayerController* PC = GetOwningPlayerController();
	if (!Eco || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FVector CamDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	const float PlayerPower = Player ? Player->GetPowerRating() : 1.f;

	for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
	{
		const AGaiaCreature* C = Ptr.Get();
		if (!C || C->IsDead() || C == Player)
		{
			continue;
		}
		const FVector Head = C->GetActorLocation() + FVector(0.f, 0.f, 110.f * C->GetActorScale3D().Z);
		const FVector ToCreature = Head - CamLoc;
		if (FVector::DotProduct(ToCreature, CamDir) <= 0.f || ToCreature.Size() > LabelMaxDistance * (bExhibition ? 0.5f : 1.f))
		{
			continue;
		}
		const FVector S = Project(Head, false);
		if (S.X < 0.f || S.Y < 0.f || S.X > Canvas->ClipX || S.Y > Canvas->ClipY)
		{
			continue;
		}

		// Couleur du nom : danger relatif au joueur (rouge = fuyez, jaune = equilibre, blanc = proie).
		const float Ratio = Player ? C->GetPowerRating() / FMath::Max(PlayerPower, 0.01f) : 1.f;
		FLinearColor NameColor = TextColor;
		FString Prefix;
		if (Player && Ratio > 1.5f) { NameColor = FLinearColor(1.f, 0.2f, 0.15f); Prefix = TEXT("DANGER "); }
		else if (Player && Ratio > 0.9f) { NameColor = FLinearColor(1.f, 0.85f, 0.2f); }

		const float W = 70.f;
		DrawBar(S.X - W * 0.5f, S.Y, W, 7.f, C->GetHealthRatio(), SpeciesColor(C->SpeciesId), TEXT(""));
		const FString Name = FString::Printf(TEXT("%sNv%d %s  G%d"), *Prefix, C->Level, *C->SpeciesId.ToString(), C->Genome.Generation);
		float TW, TH;
		GetTextSize(Name, TW, TH, GEngine->GetSmallFont());
		DrawText(Name, NameColor, S.X - TW * 0.5f, S.Y - TH - 2.f, GEngine->GetSmallFont());

		const FString Info = StateLabel(C) + TEXT(" ") + AbilityLetters(C);
		GetTextSize(Info, TW, TH, GEngine->GetSmallFont());
		DrawText(Info, C->BehaviorState == EGaiaBehaviorState::Hunt ? FLinearColor(1.f, 0.4f, 0.3f) : DimColor,
			S.X - TW * 0.5f, S.Y + 9.f, GEngine->GetSmallFont());
	}
}

// ------------------------------------------------------------------------------------------------
// Ecosysteme
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawEcosystemPanel(float X, float Y)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco)
	{
		return;
	}
	const AGaiaWorldGenerator* Gen = Eco->GetWorldGenerator();
	const AGaiaFloraManager* Flora = Eco->GetFloraManager();
	const AGaiaEvolutionManager* Evo = Eco->GetEvolutionManager();

	DrawPanel(X, Y, 450.f, 170.f);
	DrawText(TEXT("ECOSYSTEME GAIA"), TitleColor, X + 10.f, Y + 8.f, GEngine->GetMediumFont());
	float Line = Y + 36.f;
	if (Gen)
	{
		DrawText(TEXT("Monde : ") + Gen->GetDescription(), TextColor, X + 10.f, Line, GEngine->GetSmallFont());
		Line += 18.f;
	}
	if (Flora)
	{
		DrawText(Flora->GetDescription(), TextColor, X + 10.f, Line, GEngine->GetSmallFont());
		Line += 18.f;
	}
	if (Evo)
	{
		for (const FGaiaSpeciesConfig& S : Evo->Species)
		{
			const FGaiaSpeciesRuntime* State = Evo->GetRuntime(S.SpeciesId);
			DrawText(FString::Printf(TEXT("%s : %d vivants  |  gen. max %d  |  naissances %d  morts %d"),
				*S.SpeciesId.ToString(), Eco->CountAliveCreatures(S.SpeciesId), State ? State->HighestGeneration : 0,
				State ? State->Births : 0, State ? State->Deaths : 0), SpeciesColor(S.SpeciesId), X + 10.f, Line, GEngine->GetSmallFont());
			Line += 18.f;
		}
	}
	if (const AGaiaGameMode* GM = GetWorld()->GetAuthGameMode<AGaiaGameMode>())
	{
		DrawText(FString::Printf(TEXT("Morts du joueur : %d"), GM->GetPlayerDeaths()), DimColor, X + 10.f, Line, GEngine->GetSmallFont());
	}
}

void AGaiaHUD::DrawFitnessGraph(float X, float Y, float W, float H)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaEvolutionManager* Evo = Eco ? Eco->GetEvolutionManager() : nullptr;
	if (!Evo)
	{
		return;
	}

	DrawPanel(X, Y, W, H);
	DrawText(TEXT("Fitness moyenne par generation"), TitleColor, X + 10.f, Y + 6.f, GEngine->GetSmallFont());
	const float GX = X + 40.f, GY = Y + 30.f, GW = W - 55.f, GH = H - 75.f;
	DrawLine(GX, GY + GH, GX + GW, GY + GH, DimColor, 1.f);
	DrawLine(GX, GY, GX, GY + GH, DimColor, 1.f);

	// Echelles communes a toutes les especes.
	int32 MaxGen = 1;
	float MaxFit = 1.f;
	for (const FGaiaSpeciesConfig& S : Evo->Species)
	{
		if (const FGaiaSpeciesRuntime* State = Evo->GetRuntime(S.SpeciesId))
		{
			MaxGen = FMath::Max(MaxGen, State->History.Num() - 1);
			for (const FGaiaGenerationStats& G : State->History)
			{
				MaxFit = FMath::Max(MaxFit, G.AvgFitness());
			}
		}
	}
	DrawText(FString::Printf(TEXT("%.0f"), MaxFit), DimColor, X + 6.f, GY - 6.f, GEngine->GetSmallFont());
	DrawText(TEXT("0"), DimColor, X + 22.f, GY + GH - 8.f, GEngine->GetSmallFont());
	DrawText(FString::Printf(TEXT("gen %d"), MaxGen), DimColor, GX + GW - 40.f, GY + GH + 2.f, GEngine->GetSmallFont());

	float LegendY = GY + GH + 18.f;
	float LegendX = X + 10.f;
	for (const FGaiaSpeciesConfig& S : Evo->Species)
	{
		const FGaiaSpeciesRuntime* State = Evo->GetRuntime(S.SpeciesId);
		const FLinearColor Color = SpeciesColor(S.SpeciesId);
		if (!State)
		{
			continue;
		}
		bool bHasPrev = false;
		float PrevX = 0.f, PrevY = 0.f;
		for (const FGaiaGenerationStats& G : State->History)
		{
			if (G.Count == 0) { continue; }
			const float PX = GX + GW * (static_cast<float>(G.Generation) / MaxGen);
			const float PY = GY + GH * (1.f - G.AvgFitness() / MaxFit);
			if (bHasPrev) { DrawLine(PrevX, PrevY, PX, PY, Color, 2.f); }
			DrawRect(Color, PX - 2.f, PY - 2.f, 4.f, 4.f);
			PrevX = PX; PrevY = PY; bHasPrev = true;
		}

		// Comparaison avant / apres : premiere et derniere generation observees.
		const FGaiaGenerationStats* First = State->History.FindByPredicate([](const FGaiaGenerationStats& G) { return G.Count > 0; });
		const FGaiaGenerationStats* Last = nullptr;
		for (int32 i = State->History.Num() - 1; i >= 0; --i)
		{
			if (State->History[i].Count > 0) { Last = &State->History[i]; break; }
		}
		FString Legend = S.SpeciesId.ToString();
		if (First && Last && First != Last)
		{
			Legend += FString::Printf(TEXT(" G%d %.0f -> G%d %.0f"), First->Generation, First->AvgFitness(), Last->Generation, Last->AvgFitness());
		}
		DrawText(Legend, Color, LegendX, LegendY, GEngine->GetSmallFont());
		float TW, TH;
		GetTextSize(Legend, TW, TH, GEngine->GetSmallFont());
		LegendX += TW + 16.f;
		if (LegendX > X + W - 120.f) { LegendX = X + 10.f; LegendY += 14.f; }
	}
}

void AGaiaHUD::DrawHelp()
{
	const float X = 20.f, Y = Canvas->ClipY - 150.f;
	DrawPanel(X, Y, 520.f, 130.f);
	const TCHAR* Lines[] = {
		TEXT("Clic (gauche/droit, maintenu) : se deplacer  -  sur une creature : attaquer  -  sur une plante : manger"),
		TEXT("Molette : zoom     S : stop     1/2/3 : choisir une mutation"),
		TEXT("Tab : mode exposition     G : monde suivant (preset)     P : exporter les cartes"),
		TEXT("Anneau : vert herbivore, rouge carnivore, orange omnivore, cyan = vous.  Nom ROUGE = fuyez !"),
		TEXT("H : masquer l'aide")
	};
	float LY = Y + 10.f;
	for (const TCHAR* L : Lines)
	{
		DrawText(L, TextColor, X + 10.f, LY, GEngine->GetSmallFont());
		LY += 22.f;
	}
}

void AGaiaHUD::DrawExhibitionOverlay(const AGaiaPlayerController* PC)
{
	// Bandes cinema.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), 0.f, 0.f, Canvas->ClipX, 70.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), 0.f, Canvas->ClipY - 90.f, Canvas->ClipX, 90.f);
	DrawText(TEXT("G A I A   -   un ecosysteme auto-regule"), TitleColor, 30.f, 18.f, GEngine->GetLargeFont());

	const FString Quote = TEXT("\"La vie n'a pas conquis la planete par le combat, mais en tissant des reseaux de cooperation.\" - d'apres Lynn Margulis");
	DrawText(Quote, DimColor, 30.f, Canvas->ClipY - 80.f, GEngine->GetSmallFont());

	if (const AGaiaExhibitionCamera* Cam = PC->GetExhibitionCamera())
	{
		if (const AGaiaCreature* C = Cam->GetFollowedCreature())
		{
			DrawText(FString::Printf(TEXT("%s  -  niveau %d  -  generation %d  -  %s %s"), *C->SpeciesId.ToString(), C->Level,
				C->Genome.Generation, *StateLabel(C), *AbilityLetters(C)), SpeciesColor(C->SpeciesId), 30.f, Canvas->ClipY - 55.f, GEngine->GetMediumFont());
		}
	}
	DrawText(TEXT("Tab : quitter le mode exposition"), DimColor, Canvas->ClipX - 260.f, Canvas->ClipY - 30.f, GEngine->GetSmallFont());

	DrawEcosystemPanel(Canvas->ClipX - 470.f, 90.f);
	DrawFitnessGraph(Canvas->ClipX - 470.f, 280.f, 450.f, 220.f);
}
