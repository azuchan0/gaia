// Projet GAIA - Gameplay : implementation du HUD.
#include "Gameplay/GaiaHUD.h"

#include "Camera/PlayerCameraManager.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Core/GaiaEdible.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fauna/GaiaCreature.h"
#include "Fauna/GaiaEvolutionManager.h"
#include "Flora/GaiaFloraManager.h"
#include "Flora/GaiaPlant.h"
#include "Gameplay/GaiaExhibitionCamera.h"
#include "Gameplay/GaiaGameMode.h"
#include "Gameplay/GaiaPlayerController.h"
#include "Gameplay/GaiaPlayerCreature.h"
#include "World/GaiaWorldGenerator.h"

namespace
{
	const FLinearColor PanelColor(0.f, 0.02f, 0.01f, 0.68f);
	const FLinearColor AccentColor(0.3f, 0.8f, 0.4f, 0.8f);
	const FLinearColor TitleColor(0.55f, 1.f, 0.6f);
	const FLinearColor TextColor(0.92f, 0.95f, 0.9f);
	const FLinearColor DimColor(0.6f, 0.65f, 0.6f);
	const FLinearColor DangerColor(1.f, 0.25f, 0.2f);
	const FLinearColor WarnColor(1.f, 0.85f, 0.2f);
	const FLinearColor SafeColor(0.45f, 1.f, 0.5f);
	const FLinearColor PlantColor(0.5f, 0.95f, 0.35f);
	const FLinearColor PlayerColor(0.f, 0.9f, 1.f);

	UFont* SmallFont() { return GEngine->GetSmallFont(); }
	UFont* MediumFont() { return GEngine->GetMediumFont(); }
	UFont* LargeFont() { return GEngine->GetLargeFont(); }

	FString DietName(EGaiaDiet Diet)
	{
		switch (Diet)
		{
		case EGaiaDiet::Herbivore: return TEXT("herbivore");
		case EGaiaDiet::Carnivore: return TEXT("carnivore");
		default: return TEXT("omnivore");
		}
	}

	FString ObjectiveVerb(EGaiaObjective Objective)
	{
		switch (Objective)
		{
		case EGaiaObjective::MoveTo: return TEXT("Aller ici");
		case EGaiaObjective::Attack: return TEXT("Attaquer");
		case EGaiaObjective::Eat: return TEXT("Manger");
		case EGaiaObjective::Follow: return TEXT("Suivre");
		case EGaiaObjective::Flee: return TEXT("Fuir");
		default: return TEXT("");
		}
	}

	FLinearColor ObjectiveColor(EGaiaObjective Objective)
	{
		switch (Objective)
		{
		case EGaiaObjective::Attack: return DangerColor;
		case EGaiaObjective::Eat: return PlantColor;
		case EGaiaObjective::Flee: return WarnColor;
		default: return PlayerColor;
		}
	}

	FString ActorTitle(const AActor* Actor)
	{
		if (const AGaiaCreature* C = Cast<AGaiaCreature>(Actor))
		{
			return FString::Printf(TEXT("%s Nv%d"), *C->SpeciesId.ToString(), C->Level);
		}
		if (const AGaiaPlant* P = Cast<AGaiaPlant>(Actor))
		{
			return P->GetSpecies().Name.ToString();
		}
		return FString();
	}

	FString SignedPercent(float Value, float Base)
	{
		if (Base <= KINDA_SMALL_NUMBER) { return FString(); }
		const float Pct = (Value / Base - 1.f) * 100.f;
		return FMath::Abs(Pct) < 0.5f ? FString(TEXT("=")) : FString::Printf(TEXT("%+.0f%%"), Pct);
	}
}

// ------------------------------------------------------------------------------------------------
// Image
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawHUD()
{
	Super::DrawHUD();
	Buttons.Reset();
	if (!Canvas)
	{
		return;
	}

	AGaiaPlayerController* PC = Cast<AGaiaPlayerController>(GetOwningPlayerController());
	const AGaiaPlayerCreature* Player = PC ? PC->GetPlayerCreature() : nullptr;
	const bool bAuto = PC && PC->IsInExhibitionMode();
	float MX = -1.f, MY = -1.f;
	if (PC && PC->GetMousePosition(MX, MY)) { MousePosition = FVector2D(MX, MY); }
	else { MousePosition = FVector2D(-1.f, -1.f); }

	SamplePopulations();
	DrawCreatureLabels(Player, bAuto);
	if (PC)
	{
		DrawWorldMarkers(PC, Player);
	}

	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float RightW = 450.f, RightX = W - RightW - 20.f;
	if (bAuto)
	{
		DrawJournal(20.f, 56.f, 430.f, 14);
		AActor* Watched = PC->GetSelectedActor();
		if (!Watched && PC->GetExhibitionCamera()) { Watched = PC->GetExhibitionCamera()->GetFollowedCreature(); }
		DrawTargetCard(PC, Player, Watched, 20.f, 370.f, true);

		const float EcoBottom = DrawEcosystemPanel(RightX, 56.f, RightW);
		DrawPopulationGraph(RightX, EcoBottom + 10.f, RightW, 190.f);
		DrawFitnessGraph(RightX, EcoBottom + 210.f, RightW, 190.f);
		DrawTraitsPanel((W - 560.f) * 0.5f, H - 150.f, 560.f);
	}
	else
	{
		float LeftY = 56.f;
		if (Player && !Player->IsDead())
		{
			DrawPlayerPanel(Player, 20.f, LeftY);
			LeftY += 200.f;
			if (AActor* Selected = PC ? PC->GetSelectedActor() : nullptr)
			{
				LeftY += DrawTargetCard(PC, Player, Selected, 20.f, LeftY, false) + 10.f;
			}
			DrawMutationChoices(Player);
		}
		else
		{
			const FString Msg = TEXT("Votre lignee s'est eteinte... une nouvelle creature emerge.");
			float TW, TH;
			GetTextSize(Msg, TW, TH, LargeFont());
			DrawText(Msg, DangerColor, (W - TW) * 0.5f, H * 0.4f, LargeFont());
		}
		const float EcoBottom = DrawEcosystemPanel(RightX, 56.f, RightW);
		DrawJournal(RightX, EcoBottom + 10.f, RightW, 6);
		if (PC && PC->IsHelpVisible())
		{
			DrawHelp();
		}
	}

	if (PC)
	{
		DrawTopBar(PC);
		DrawCursorTooltip(PC, Player);
	}
}

bool AGaiaHUD::HitTestButton(const FVector2D& ScreenPosition, FName& OutId) const
{
	for (int32 i = Buttons.Num() - 1; i >= 0; --i)
	{
		if (Buttons[i].Rect.IsInside(ScreenPosition))
		{
			OutId = Buttons[i].Id;
			return true;
		}
	}
	return false;
}

// ------------------------------------------------------------------------------------------------
// Outils
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawPanel(float X, float Y, float W, float H, const FLinearColor& Accent)
{
	DrawRect(PanelColor, X, Y, W, H);
	DrawRect(Accent, X, Y, W, 2.f);
}

void AGaiaHUD::DrawBar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X, Y, W, H);
	DrawRect(Color, X + 1.f, Y + 1.f, (W - 2.f) * FMath::Clamp(Ratio, 0.f, 1.f), H - 2.f);
	if (!Label.IsEmpty())
	{
		DrawText(Label, FLinearColor::White, X + 6.f, Y + 1.f, SmallFont());
	}
}

bool AGaiaHUD::DrawButton(FName Id, const FString& Label, float X, float Y, float W, float H, bool bActive, const FLinearColor& Accent)
{
	const FBox2D Rect(FVector2D(X, Y), FVector2D(X + W, Y + H));
	const bool bHover = Rect.IsInside(MousePosition);
	FLinearColor Back = bActive ? Accent * 0.55f : FLinearColor(0.05f, 0.08f, 0.06f, 0.9f);
	if (bHover) { Back = Accent * (bActive ? 0.75f : 0.35f); }
	Back.A = 0.92f;
	DrawRect(Back, X, Y, W, H);
	const FLinearColor Edge(Accent.R, Accent.G, Accent.B, bHover || bActive ? 1.f : 0.45f);
	DrawLine(X, Y, X + W, Y, Edge, 1.f);
	DrawLine(X, Y + H, X + W, Y + H, Edge, 1.f);
	DrawLine(X, Y, X, Y + H, Edge, 1.f);
	DrawLine(X + W, Y, X + W, Y + H, Edge, 1.f);
	float TW, TH;
	GetTextSize(Label, TW, TH, SmallFont());
	DrawText(Label, bActive || bHover ? FLinearColor::White : TextColor, X + (W - TW) * 0.5f, Y + (H - TH) * 0.5f, SmallFont());
	Buttons.Add({ Rect, Id });
	return bHover;
}

bool AGaiaHUD::ProjectToScreen(const FVector& World, FVector2D& OutScreen) const
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FVector CamDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	if (FVector::DotProduct(World - CamLoc, CamDir) <= 10.f)
	{
		return false; // derriere la camera
	}
	const FVector S = Project(World, false);
	OutScreen = FVector2D(S.X, S.Y);
	return true;
}

bool AGaiaHUD::GetScreenBounds(const AActor* Actor, FBox2D& OutBox) const
{
	if (!Actor)
	{
		return false;
	}
	FVector Origin, Extent;
	if (const AGaiaPlant* Plant = Cast<AGaiaPlant>(Actor))
	{
		Origin = Plant->GetActorLocation() + FVector(0.f, 0.f, 90.f);
		Extent = FVector(70.f, 70.f, 90.f);
	}
	else
	{
		Actor->GetActorBounds(true, Origin, Extent);
		Extent = Extent.ComponentMin(FVector(250.f)); // bornes trop larges (anneau, composants detaches)
	}
	OutBox = FBox2D(ForceInit);
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector Corner = Origin + Extent * FVector((i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f);
		FVector2D S;
		if (!ProjectToScreen(Corner, S))
		{
			return false;
		}
		OutBox += S;
	}
	// Taille minimale : une cible lointaine reste visible.
	const FVector2D Center = OutBox.GetCenter();
	const FVector2D Half = (OutBox.GetExtent()).ComponentMax(FVector2D(14.f, 14.f));
	OutBox = FBox2D(Center - Half, Center + Half);
	return true;
}

void AGaiaHUD::DrawBrackets(const FBox2D& Box, const FLinearColor& Color, float Thickness)
{
	const float L = FMath::Clamp(Box.GetSize().GetMin() * 0.3f, 6.f, 18.f);
	const FVector2D A = Box.Min, B = Box.Max;
	DrawLine(A.X, A.Y, A.X + L, A.Y, Color, Thickness); DrawLine(A.X, A.Y, A.X, A.Y + L, Color, Thickness);
	DrawLine(B.X, A.Y, B.X - L, A.Y, Color, Thickness); DrawLine(B.X, A.Y, B.X, A.Y + L, Color, Thickness);
	DrawLine(A.X, B.Y, A.X + L, B.Y, Color, Thickness); DrawLine(A.X, B.Y, A.X, B.Y - L, Color, Thickness);
	DrawLine(B.X, B.Y, B.X - L, B.Y, Color, Thickness); DrawLine(B.X, B.Y, B.X, B.Y - L, Color, Thickness);
}

void AGaiaHUD::DrawGroundRing(const FVector& Center, float Radius, const FLinearColor& Color)
{
	const int32 Segments = 20;
	FVector2D Prev;
	bool bPrev = false;
	for (int32 i = 0; i <= Segments; ++i)
	{
		const float A = 2.f * PI * i / Segments;
		FVector2D S;
		const bool bOk = ProjectToScreen(Center + FVector(FMath::Cos(A) * Radius, FMath::Sin(A) * Radius, 10.f), S);
		if (bOk && bPrev) { DrawLine(Prev.X, Prev.Y, S.X, S.Y, Color, 2.f); }
		Prev = S;
		bPrev = bOk;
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
	case EGaiaBehaviorState::Hunt:		return TEXT("! chasse");
	case EGaiaBehaviorState::Flee:		return TEXT("~ fuite");
	case EGaiaBehaviorState::Eat:		return TEXT("mange");
	case EGaiaBehaviorState::SeekFood:	return TEXT("cherche a manger");
	case EGaiaBehaviorState::Wander:	return TEXT("troupeau");
	default:							return TEXT("repos");
	}
}

FString AGaiaHUD::FormatTime(float Seconds)
{
	const int32 S = FMath::Max(0, FMath::FloorToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
}

FLinearColor AGaiaHUD::SpeciesColor(FName SpeciesId)
{
	if (SpeciesId == TEXT("Paturon")) { return FLinearColor(0.3f, 1.f, 0.35f); }
	if (SpeciesId == TEXT("Croc")) { return FLinearColor(1.f, 0.25f, 0.2f); }
	if (SpeciesId == TEXT("Colosse")) { return FLinearColor(1.f, 0.6f, 0.1f); }
	if (SpeciesId == TEXT("Joueur")) { return PlayerColor; }
	if (SpeciesId.IsNone()) { return TextColor; }
	const uint32 Hash = GetTypeHash(SpeciesId);
	return FLinearColor::MakeFromHSV8(static_cast<uint8>(Hash & 255), 200, 255);
}

float AGaiaHUD::ThreatRatio(const AGaiaCreature* Other, const AGaiaPlayerCreature* Player)
{
	return Player ? Other->GetPowerRating() / FMath::Max(Player->GetPowerRating(), 0.01f) : 1.f;
}

// ------------------------------------------------------------------------------------------------
// Bandeau du haut
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawTopBar(const AGaiaPlayerController* PC)
{
	const float W = Canvas->ClipX, BarH = 40.f;
	DrawRect(FLinearColor(0.f, 0.015f, 0.01f, 0.82f), 0.f, 0.f, W, BarH);
	DrawRect(AccentColor, 0.f, BarH - 2.f, W, 2.f);
	DrawText(TEXT("GAIA"), TitleColor, 16.f, 8.f, MediumFont());

	const bool bAuto = PC->IsInExhibitionMode();
	DrawButton(TEXT("Mode.Play"), TEXT("JOUER"), 80.f, 6.f, 90.f, 28.f, !bAuto, PlayerColor);
	DrawButton(TEXT("Mode.Auto"), TEXT("AUTO  (Tab)"), 176.f, 6.f, 110.f, 28.f, bAuto, WarnColor);

	// Statut central : objectif en cours (Jouer) ou plan de la camera (Auto).
	FString Status;
	FLinearColor StatusColor = TextColor;
	if (bAuto)
	{
		const AGaiaExhibitionCamera* Cam = PC->GetExhibitionCamera();
		const AGaiaCreature* Filmed = Cam ? Cam->GetFollowedCreature() : nullptr;
		Status = Filmed ? FString::Printf(TEXT("Camera : %s %s"), Cam->IsFocusLocked() ? TEXT("vous suivez") : TEXT("le realisateur suit"), *ActorTitle(Filmed))
			: FString(TEXT("Camera : vue d'ensemble   -   cliquez une creature pour la suivre"));
		StatusColor = Filmed ? SpeciesColor(Filmed->SpeciesId) : DimColor;
	}
	else if (PC->GetObjective() != EGaiaObjective::None)
	{
		const AActor* Target = PC->GetObjectiveTarget();
		Status = TEXT("Objectif : ") + ObjectiveVerb(PC->GetObjective()) + (Target ? TEXT("  ") + ActorTitle(Target) : FString());
		StatusColor = ObjectiveColor(PC->GetObjective());
	}
	else
	{
		Status = TEXT("Cliquez le sol pour vous deplacer, une creature ou une plante pour choisir un objectif");
		StatusColor = DimColor;
	}
	float TW, TH;
	GetTextSize(Status, TW, TH, SmallFont());
	DrawText(Status, StatusColor, FMath::Max(300.f, (W - TW) * 0.5f), (BarH - TH) * 0.5f, SmallFont());

	// Vitesse de simulation, temps, aide.
	float X = W - 20.f;
	X -= 70.f;
	DrawButton(TEXT("Help"), PC->IsHelpVisible() ? TEXT("Aide (H)") : TEXT("Aide (H)"), X, 6.f, 70.f, 28.f, PC->IsHelpVisible(), AccentColor);
	X -= 90.f;
	DrawText(TEXT("t = ") + FormatTime(GetWorld()->GetTimeSeconds()), TextColor, X, 12.f, SmallFont());
	const TArray<float>& Speeds = PC->TimeSpeeds;
	for (int32 i = Speeds.Num() - 1; i >= 0; --i)
	{
		X -= 44.f;
		DrawButton(*FString::Printf(TEXT("Speed.%d"), i), FString::Printf(TEXT("x%.0f"), Speeds[i]), X, 6.f, 40.f, 28.f,
			PC->GetTimeSpeedIndex() == i, WarnColor);
	}
	X -= 64.f;
	DrawText(TEXT("Vitesse"), DimColor, X, 12.f, SmallFont());
}

// ------------------------------------------------------------------------------------------------
// Monde : etiquettes, selection, objectif
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawCreatureLabels(const AGaiaPlayerCreature* Player, bool bAuto)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const APlayerController* PC = GetOwningPlayerController();
	if (!Eco || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
	{
		const AGaiaCreature* C = Ptr.Get();
		if (!C || C->IsDead() || (C == Player && !bAuto))
		{
			continue;
		}
		const FVector Head = C->GetActorLocation() + FVector(0.f, 0.f, 110.f * C->GetActorScale3D().Z);
		if (FVector::Dist(Head, CamLoc) > LabelMaxDistance * (bAuto ? 0.5f : 1.f))
		{
			continue;
		}
		FVector2D S;
		if (!ProjectToScreen(Head, S) || S.X < 0.f || S.Y < 0.f || S.X > Canvas->ClipX || S.Y > Canvas->ClipY)
		{
			continue;
		}

		// Couleur du nom : danger relatif au joueur (rouge = fuyez, jaune = equilibre, blanc = proie).
		const float Ratio = (Player && C != Player) ? ThreatRatio(C, Player) : 1.f;
		FLinearColor NameColor = C == Player ? PlayerColor : TextColor;
		FString Prefix = C == Player ? TEXT("VOUS ") : TEXT("");
		if (Player && C != Player && !bAuto)
		{
			if (Ratio > 1.5f) { NameColor = DangerColor; Prefix = TEXT("DANGER "); }
			else if (Ratio > 0.9f) { NameColor = WarnColor; }
		}

		const float W = 70.f;
		DrawBar(S.X - W * 0.5f, S.Y, W, 7.f, C->GetHealthRatio(), SpeciesColor(C->SpeciesId), TEXT(""));
		const FString Name = FString::Printf(TEXT("%sNv%d %s  G%d"), *Prefix, C->Level, *C->SpeciesId.ToString(), C->Genome.Generation);
		float TW, TH;
		GetTextSize(Name, TW, TH, SmallFont());
		DrawText(Name, NameColor, S.X - TW * 0.5f, S.Y - TH - 2.f, SmallFont());

		const FString Info = StateLabel(C) + TEXT(" ") + AbilityLetters(C);
		GetTextSize(Info, TW, TH, SmallFont());
		DrawText(Info, C->BehaviorState == EGaiaBehaviorState::Hunt ? FLinearColor(1.f, 0.4f, 0.3f) : DimColor,
			S.X - TW * 0.5f, S.Y + 9.f, SmallFont());
	}
}

void AGaiaHUD::DrawWorldMarkers(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player)
{
	const float Pulse = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5.f);

	// Cible survolee : crochets fins.
	AActor* Hovered = PC->GetHoveredActor();
	AActor* Selected = PC->GetSelectedActor();
	FBox2D Box;
	if (Hovered && Hovered != Selected && GetScreenBounds(Hovered, Box))
	{
		DrawBrackets(Box, FLinearColor(1.f, 1.f, 1.f, 0.85f), 1.5f);
	}

	// Cible selectionnee : crochets epais, couleur selon la relation.
	if (Selected && GetScreenBounds(Selected, Box))
	{
		FLinearColor C = PlantColor;
		if (const AGaiaCreature* Creature = Cast<AGaiaCreature>(Selected))
		{
			const float Ratio = ThreatRatio(Creature, Player);
			C = PC->IsInExhibitionMode() ? SpeciesColor(Creature->SpeciesId) : (Ratio > 1.5f ? DangerColor : (Ratio > 0.9f ? WarnColor : SafeColor));
		}
		C.A = Pulse;
		Box = Box.ExpandBy(4.f);
		DrawBrackets(Box, C, 3.f);
	}

	// Objectif en cours : trait de la creature vers la cible + anneau a destination.
	if (!PC->IsInExhibitionMode() && Player && !Player->IsDead() && PC->GetObjective() != EGaiaObjective::None)
	{
		const EGaiaObjective Obj = PC->GetObjective();
		const AActor* Target = PC->GetObjectiveTarget();
		FVector Goal = Obj == EGaiaObjective::MoveTo ? PC->GetObjectiveLocation() : (Target ? Target->GetActorLocation() : PC->GetObjectiveLocation());
		FLinearColor C = ObjectiveColor(Obj);
		C.A = 0.85f;
		FVector2D A, B;
		if (Obj != EGaiaObjective::Flee && ProjectToScreen(Player->GetActorLocation(), A) && ProjectToScreen(Goal, B))
		{
			// Trait pointille.
			const FVector2D D = B - A;
			const float Len = D.Size();
			const int32 Dashes = FMath::Clamp(FMath::FloorToInt(Len / 14.f), 1, 80);
			for (int32 i = 0; i < Dashes; i += 2)
			{
				const FVector2D P0 = A + D * (static_cast<float>(i) / Dashes);
				const FVector2D P1 = A + D * (static_cast<float>(i + 1) / Dashes);
				DrawLine(P0.X, P0.Y, P1.X, P1.Y, C, 2.f);
			}
		}
		if (Obj == EGaiaObjective::MoveTo)
		{
			DrawGroundRing(Goal, 50.f + 20.f * Pulse, C);
		}
	}
}

void AGaiaHUD::DrawCursorTooltip(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player)
{
	const AActor* Hovered = PC->GetHoveredActor();
	if (!Hovered || MousePosition.X < 0.f)
	{
		return;
	}
	const bool bAuto = PC->IsInExhibitionMode();
	FString Title = ActorTitle(Hovered);
	FString Detail, Hint;
	FLinearColor TitleCol = TextColor;
	if (const AGaiaCreature* C = Cast<AGaiaCreature>(Hovered))
	{
		TitleCol = SpeciesColor(C->SpeciesId);
		const float Ratio = ThreatRatio(C, Player);
		Detail = FString::Printf(TEXT("%s - G%d - %s"), *DietName(C->Diet), C->Genome.Generation, *StateLabel(C));
		if (bAuto)
		{
			Hint = TEXT("Clic : suivre avec la camera");
		}
		else
		{
			Detail += Ratio > 1.5f ? TEXT("   DANGER : fuyez !") : (Ratio > 0.9f ? TEXT("   combat serre") : TEXT("   proie facile"));
			Hint = TEXT("Clic : choisir un objectif    Clic droit : attaquer");
		}
	}
	else if (const AGaiaPlant* P = Cast<AGaiaPlant>(Hovered))
	{
		TitleCol = PlantColor;
		const bool bEdible = IGaiaEdible::Execute_IsEdible(const_cast<AGaiaPlant*>(P));
		Detail = FString::Printf(TEXT("Plante L-system - croissance %.0f %%%s"), P->GetGrowth() * 100.f, bEdible ? TEXT("") : TEXT(" (repousse)"));
		Hint = bAuto ? TEXT("") : TEXT("Clic : choisir un objectif    Clic droit : manger");
	}

	float W1, H1, W2, H2, W3, H3;
	GetTextSize(Title, W1, H1, MediumFont());
	GetTextSize(Detail, W2, H2, SmallFont());
	GetTextSize(Hint, W3, H3, SmallFont());
	const float W = FMath::Max3(W1, W2, W3) + 20.f;
	const float H = H1 + H2 + (Hint.IsEmpty() ? 0.f : H3 + 4.f) + 16.f;
	float X = MousePosition.X + 22.f, Y = MousePosition.Y + 20.f;
	if (X + W > Canvas->ClipX) { X = MousePosition.X - W - 10.f; }
	if (Y + H > Canvas->ClipY) { Y = MousePosition.Y - H - 10.f; }
	DrawPanel(X, Y, W, H, FLinearColor(TitleCol.R, TitleCol.G, TitleCol.B, 0.9f));
	DrawText(Title, TitleCol, X + 10.f, Y + 6.f, MediumFont());
	DrawText(Detail, TextColor, X + 10.f, Y + 8.f + H1, SmallFont());
	if (!Hint.IsEmpty())
	{
		DrawText(Hint, WarnColor, X + 10.f, Y + 12.f + H1 + H2, SmallFont());
	}
}

// ------------------------------------------------------------------------------------------------
// Mode Jouer
// ------------------------------------------------------------------------------------------------

void AGaiaHUD::DrawPlayerPanel(const AGaiaPlayerCreature* Player, float X, float Y)
{
	const float W = 340.f;
	DrawPanel(X, Y, W, 190.f, FLinearColor(0.f, 0.9f, 1.f, 0.8f));
	DrawText(FString::Printf(TEXT("VOTRE CREATURE  -  Niveau %d"), Player->Level), PlayerColor, X + 10.f, Y + 8.f, MediumFont());

	DrawBar(X + 10.f, Y + 38.f, W - 20.f, 18.f, Player->GetHealthRatio(), FLinearColor(0.85f, 0.15f, 0.1f),
		FString::Printf(TEXT("PV %.0f / %.0f"), Player->Health, Player->MaxHealth));
	DrawBar(X + 10.f, Y + 60.f, W - 20.f, 18.f, Player->GetEnergyRatio(), FLinearColor(0.95f, 0.75f, 0.1f),
		FString::Printf(TEXT("Energie %.0f / %.0f%s"), Player->Energy, Player->MaxEnergy, Player->Energy <= 0.f ? TEXT("  - FAMINE : mangez !") : TEXT("")));
	DrawBar(X + 10.f, Y + 82.f, W - 20.f, 18.f, Player->XP / FMath::Max(1.f, Player->XPToNextLevel), FLinearColor(0.3f, 0.6f, 1.f),
		FString::Printf(TEXT("XP %.0f / %.0f  (manger et chasser font evoluer)"), Player->XP, Player->XPToNextLevel));

	DrawText(FString::Printf(TEXT("Degats %.0f   Armure %.0f%%   Vitesse %.0f   Regen %.1f/s"),
		Player->Damage, Player->Armor * 100.f, Player->MoveSpeed, Player->Regen), TextColor, X + 10.f, Y + 106.f, SmallFont());
	DrawText(FString::Printf(TEXT("Puissance %.1f   Proies %d   Nourriture %.0f"), Player->GetPowerRating(), Player->Kills, Player->FoodEaten),
		TextColor, X + 10.f, Y + 124.f, SmallFont());

	FString MutationList;
	for (const FGaiaMutation& M : Player->Mutations)
	{
		MutationList += M.DisplayName.ToString() + TEXT("  ");
	}
	DrawText(MutationList.IsEmpty() ? TEXT("Mutations : aucune") : TEXT("Mutations : ") + MutationList, DimColor, X + 10.f, Y + 146.f, SmallFont());
	DrawText(AbilityLetters(Player), FLinearColor(1.f, 0.8f, 0.3f), X + 10.f, Y + 164.f, SmallFont());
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
	const float Y0 = Canvas->ClipY - CardH - 40.f;

	const FString Title = FString::Printf(TEXT("EVOLUTION !  Cliquez une mutation (ou touches 1 - %d)"), N);
	float TW, TH;
	GetTextSize(Title, TW, TH, MediumFont());
	DrawText(Title, WarnColor, (Canvas->ClipX - TW) * 0.5f, Y0 - 30.f, MediumFont());

	for (int32 i = 0; i < N; ++i)
	{
		const FGaiaMutation& M = Player->PendingChoices[i];
		const float X = X0 + i * (CardW + Gap);
		const FBox2D Rect(FVector2D(X, Y0), FVector2D(X + CardW, Y0 + CardH));
		const bool bHover = Rect.IsInside(MousePosition);
		DrawPanel(X, Y0, CardW, CardH, M.Color);
		if (bHover) { DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.08f), X, Y0, CardW, CardH); }
		DrawRect(M.Color, X, Y0 + CardH - 6.f, CardW, 6.f);
		DrawText(FString::Printf(TEXT("[%d] %s"), i + 1, *M.DisplayName.ToString()), bHover ? FLinearColor::White : TitleColor, X + 10.f, Y0 + 10.f, MediumFont());
		static const TCHAR* StyleNames[] = { TEXT("Offensive"), TEXT("Defensive"), TEXT("Mobilite"), TEXT("Symbiose") };
		static const TCHAR* SlotNames[] = { TEXT("Tete"), TEXT("Dos"), TEXT("Queue"), TEXT("Pattes"), TEXT("Corps") };
		DrawText(FString::Printf(TEXT("%s  -  %s"), StyleNames[static_cast<int32>(M.Style)], SlotNames[static_cast<int32>(M.Slot)]),
			DimColor, X + 10.f, Y0 + 40.f, SmallFont());
		// Description coupee a la largeur de la carte.
		TArray<FString> Words;
		M.Description.ToString().ParseIntoArrayWS(Words);
		FString Line;
		float LineY = Y0 + 60.f;
		for (const FString& Word : Words)
		{
			const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			float LW, LH;
			GetTextSize(Candidate, LW, LH, SmallFont());
			if (LW > CardW - 20.f && !Line.IsEmpty())
			{
				DrawText(Line, TextColor, X + 10.f, LineY, SmallFont());
				LineY += 16.f;
				Line = Word;
			}
			else
			{
				Line = Candidate;
			}
		}
		if (!Line.IsEmpty() && LineY < Y0 + CardH - 16.f)
		{
			DrawText(Line, TextColor, X + 10.f, LineY, SmallFont());
		}
		Buttons.Add({ Rect, FName(*FString::Printf(TEXT("Mut.%d"), i)) });
	}
}

float AGaiaHUD::DrawTargetCard(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player, AActor* Target, float X, float Y, bool bAuto)
{
	const float W = bAuto ? 430.f : 340.f;
	const AGaiaCreature* C = Cast<AGaiaCreature>(Target);
	const AGaiaPlant* P = Cast<AGaiaPlant>(Target);

	if (!C && !P)
	{
		if (!bAuto)
		{
			return 0.f;
		}
		// Mode auto sans creature filmee : rappel des commandes de camera.
		DrawPanel(X, Y, W, 86.f, WarnColor);
		DrawText(TEXT("CAMERA"), WarnColor, X + 10.f, Y + 8.f, MediumFont());
		DrawText(TEXT("Vue d'ensemble. Cliquez une creature pour la suivre, molette = zoom."), DimColor, X + 10.f, Y + 32.f, SmallFont());
		DrawButton(TEXT("Cam.Next"), TEXT("Plan suivant"), X + 10.f, Y + 52.f, 130.f, 26.f, false, WarnColor);
		DrawButton(TEXT("Cam.Player"), TEXT("Suivre ma creature"), X + 150.f, Y + 52.f, 160.f, 26.f, false, PlayerColor);
		return 86.f;
	}

	const float H = C ? (bAuto ? 226.f : 246.f) : 130.f;
	const FLinearColor Accent = C ? SpeciesColor(C->SpeciesId) : PlantColor;
	DrawPanel(X, Y, W, H, Accent);
	float LY = Y + 8.f;

	if (C)
	{
		const bool bIsPlayer = C == Player;
		DrawText((bIsPlayer ? TEXT("VOTRE CREATURE  ") : TEXT("")) + ActorTitle(C), Accent, X + 10.f, LY, MediumFont());
		LY += 26.f;
		DrawText(FString::Printf(TEXT("%s  -  generation %d  -  %s"), *DietName(C->Diet), C->Genome.Generation, *StateLabel(C)), TextColor, X + 10.f, LY, SmallFont());
		LY += 20.f;
		DrawBar(X + 10.f, LY, W - 20.f, 16.f, C->GetHealthRatio(), FLinearColor(0.85f, 0.15f, 0.1f), FString::Printf(TEXT("PV %.0f / %.0f"), C->Health, C->MaxHealth));
		LY += 19.f;
		DrawBar(X + 10.f, LY, W - 20.f, 16.f, C->GetEnergyRatio(), FLinearColor(0.95f, 0.75f, 0.1f), FString::Printf(TEXT("Energie %.0f / %.0f"), C->Energy, C->MaxEnergy));
		LY += 22.f;

		// Lecture du rapport de force : c'est l'information qui guide le choix d'objectif.
		if (!bAuto && Player && !bIsPlayer)
		{
			const float Ratio = ThreatRatio(C, Player);
			const FString Verdict = Ratio > 1.5f ? FString::Printf(TEXT("Force x%.1f de la votre : DANGER, mieux vaut fuir"), Ratio)
				: Ratio > 0.9f ? FString::Printf(TEXT("Force x%.1f de la votre : combat serre"), Ratio)
				: FString::Printf(TEXT("Force x%.1f de la votre : proie a votre portee"), Ratio);
			DrawText(Verdict, Ratio > 1.5f ? DangerColor : (Ratio > 0.9f ? WarnColor : SafeColor), X + 10.f, LY, SmallFont());
			LY += 18.f;
		}
		const FGaiaGenome& G = C->Genome;
		DrawText(FString::Printf(TEXT("Genes : taille %.2f   vitesse %.2f   perception %.2f"), G.Size, G.Speed, G.Perception), DimColor, X + 10.f, LY, SmallFont());
		LY += 16.f;
		DrawText(FString::Printf(TEXT("            agressivite %.2f   sociabilite %.2f"), G.Aggression, G.Sociability), DimColor, X + 10.f, LY, SmallFont());
		LY += 18.f;
		FString MutationList;
		for (const FGaiaMutation& M : C->Mutations) { MutationList += M.DisplayName.ToString() + TEXT("  "); }
		DrawText(FString::Printf(TEXT("Mutations : %s %s"), MutationList.IsEmpty() ? TEXT("aucune") : *MutationList, *AbilityLetters(C)),
			DimColor, X + 10.f, LY, SmallFont());
		LY += 18.f;
		if (bAuto)
		{
			DrawText(FString::Printf(TEXT("Age %s   proies %d   descendants %d   fitness %.0f"), *FormatTime(C->TimeAlive), C->Kills, C->Offspring, C->GetFitness()),
				DimColor, X + 10.f, LY, SmallFont());
			LY += 18.f;
		}
	}
	else
	{
		const bool bEdible = IGaiaEdible::Execute_IsEdible(const_cast<AGaiaPlant*>(P));
		DrawText(ActorTitle(P), PlantColor, X + 10.f, LY, MediumFont());
		LY += 26.f;
		DrawText(TEXT("Plante generee par L-system, nourrie par la biomasse de l'automate"), DimColor, X + 10.f, LY, SmallFont());
		LY += 20.f;
		DrawBar(X + 10.f, LY, W - 20.f, 16.f, P->GetGrowth(), PlantColor,
			FString::Printf(TEXT("Croissance %.0f %%%s"), P->GetGrowth() * 100.f, bEdible ? TEXT("") : TEXT(" - broutee, elle repousse")));
		LY += 26.f;
	}

	// ---- Selecteur d'objectif
	const float BY = Y + H - 34.f;
	const float BH = 26.f;
	if (bAuto)
	{
		if (C)
		{
			const AGaiaExhibitionCamera* Cam = PC->GetExhibitionCamera();
			const bool bWatching = Cam && Cam->IsFocusLocked() && Cam->GetFollowedCreature() == C;
			DrawButton(TEXT("Obj.Watch"), bWatching ? TEXT("Camera : suivie") : TEXT("Suivre avec la camera"), X + 10.f, BY, 170.f, BH, bWatching, WarnColor);
			DrawButton(TEXT("Cam.Next"), TEXT("Plan suivant"), X + 190.f, BY, 110.f, BH, false, WarnColor);
			DrawButton(TEXT("Cam.Player"), TEXT("Ma creature"), X + 310.f, BY, 110.f, BH, false, PlayerColor);
		}
		return H;
	}

	DrawText(TEXT("OBJECTIF :"), WarnColor, X + 10.f, BY - 18.f, SmallFont());
	const EGaiaObjective Current = PC->GetObjectiveTarget() == Target ? PC->GetObjective() : EGaiaObjective::None;
	const float BW = 76.f, Gap = 6.f;
	float BX = X + 10.f;
	if (C && C != Player)
	{
		const float Ratio = ThreatRatio(C, Player);
		DrawButton(TEXT("Obj.Attack"), Ratio > 1.5f ? TEXT("Attaquer !") : TEXT("Attaquer"), BX, BY, BW, BH, Current == EGaiaObjective::Attack, DangerColor); BX += BW + Gap;
		DrawButton(TEXT("Obj.Follow"), TEXT("Suivre"), BX, BY, BW, BH, Current == EGaiaObjective::Follow, PlayerColor); BX += BW + Gap;
		DrawButton(TEXT("Obj.Flee"), TEXT("Fuir"), BX, BY, BW, BH, Current == EGaiaObjective::Flee, WarnColor); BX += BW + Gap;
	}
	else if (P)
	{
		DrawButton(TEXT("Obj.Eat"), TEXT("Manger"), BX, BY, BW, BH, Current == EGaiaObjective::Eat, PlantColor); BX += BW + Gap;
		DrawButton(TEXT("Obj.Go"), TEXT("Y aller"), BX, BY, BW, BH, false, PlayerColor); BX += BW + Gap;
		BX += BW + Gap;
	}
	DrawButton(TEXT("Obj.Close"), TEXT("Fermer"), X + W - BW - 10.f, BY, BW, BH, false, DimColor);
	return H;
}

void AGaiaHUD::DrawHelp()
{
	const TCHAR* Lines[] = {
		TEXT("Clic gauche sol : se deplacer (maintenu = suivre le curseur)"),
		TEXT("Clic gauche creature / plante : la selectionner et choisir un objectif"),
		TEXT("Clic droit : action rapide (attaquer, manger, aller)      Echap : deselectionner      S : stop"),
		TEXT("Molette : zoom      1 / 2 / 3 ou clic : choisir une mutation"),
		TEXT("Tab : mode AUTO (l'IA joue, la camera filme l'evolution)      + / - : vitesse"),
		TEXT("G : monde suivant      P : exporter les cartes      H : masquer l'aide"),
		TEXT("Anneau : vert herbivore, rouge carnivore, orange omnivore, cyan = vous.  Nom ROUGE = fuyez !")
	};
	const float W = 560.f, H = 20.f + UE_ARRAY_COUNT(Lines) * 19.f;
	const float X = 20.f, Y = Canvas->ClipY - H - 20.f;
	DrawPanel(X, Y, W, H);
	float LY = Y + 10.f;
	for (const TCHAR* L : Lines)
	{
		DrawText(L, TextColor, X + 10.f, LY, SmallFont());
		LY += 19.f;
	}
}

// ------------------------------------------------------------------------------------------------
// Ecosysteme
// ------------------------------------------------------------------------------------------------

float AGaiaHUD::DrawEcosystemPanel(float X, float Y, float W)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco)
	{
		return Y;
	}
	const AGaiaWorldGenerator* Gen = Eco->GetWorldGenerator();
	const AGaiaFloraManager* Flora = Eco->GetFloraManager();
	const AGaiaEvolutionManager* Evo = Eco->GetEvolutionManager();

	const int32 NumSpecies = Evo ? Evo->Species.Num() : 0;
	const float H = 64.f + 18.f * (NumSpecies + 2);
	DrawPanel(X, Y, W, H);
	DrawText(TEXT("ECOSYSTEME"), TitleColor, X + 10.f, Y + 8.f, MediumFont());
	float Line = Y + 36.f;
	if (Gen)
	{
		DrawText(TEXT("Monde : ") + Gen->GetDescription(), TextColor, X + 10.f, Line, SmallFont());
		Line += 18.f;
	}
	if (Flora)
	{
		DrawText(Flora->GetDescription(), TextColor, X + 10.f, Line, SmallFont());
		Line += 18.f;
	}
	if (Evo)
	{
		for (const FGaiaSpeciesConfig& S : Evo->Species)
		{
			const FGaiaSpeciesRuntime* State = Evo->GetRuntime(S.SpeciesId);
			DrawRect(SpeciesColor(S.SpeciesId), X + 10.f, Line + 4.f, 8.f, 8.f);
			DrawText(FString::Printf(TEXT("%s : %d vivants  |  generation max %d  |  naissances %d  morts %d"),
				*S.SpeciesId.ToString(), Eco->CountAliveCreatures(S.SpeciesId), State ? State->HighestGeneration : 0,
				State ? State->Births : 0, State ? State->Deaths : 0), SpeciesColor(S.SpeciesId), X + 24.f, Line, SmallFont());
			Line += 18.f;
		}
	}
	if (const AGaiaGameMode* GM = GetWorld()->GetAuthGameMode<AGaiaGameMode>())
	{
		DrawText(FString::Printf(TEXT("Morts du joueur : %d"), GM->GetPlayerDeaths()), DimColor, X + 10.f, Line, SmallFont());
	}
	return Y + H;
}

void AGaiaHUD::DrawJournal(float X, float Y, float W, int32 MaxLines)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco)
	{
		return;
	}
	const TArray<FGaiaEcoEvent>& Events = Eco->GetEvents();
	const float H = 34.f + MaxLines * 18.f;
	DrawPanel(X, Y, W, H);
	DrawText(TEXT("JOURNAL DE L'EVOLUTION"), TitleColor, X + 10.f, Y + 7.f, SmallFont());
	if (Events.Num() == 0)
	{
		DrawText(TEXT("Rien de notable pour l'instant..."), DimColor, X + 10.f, Y + 30.f, SmallFont());
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	float LY = Y + 28.f;
	int32 Shown = 0;
	for (int32 i = Events.Num() - 1; i >= 0 && Shown < MaxLines; --i, ++Shown)
	{
		const FGaiaEcoEvent& E = Events[i];
		FLinearColor C = SpeciesColor(E.Species);
		if (E.Importance == 0) { C = C * 0.75f; }
		C.A = FMath::Clamp(1.2f - (Now - E.Time) / 120.f, 0.45f, 1.f);
		const FString Line = FString::Printf(TEXT("%s  %s%s"), *FormatTime(E.Time), E.Importance >= 2 ? TEXT("* ") : TEXT(""), *E.Text);
		DrawText(Line, C, X + 10.f, LY, SmallFont());
		LY += 18.f;
	}
}

void AGaiaHUD::SamplePopulations()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastPopulationSample < PopulationSampleInterval)
	{
		return;
	}
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaEvolutionManager* Evo = Eco ? Eco->GetEvolutionManager() : nullptr;
	if (!Evo)
	{
		return;
	}
	LastPopulationSample = Now;
	for (const FGaiaSpeciesConfig& S : Evo->Species)
	{
		TArray<int32>& History = PopulationHistory.FindOrAdd(S.SpeciesId);
		History.Add(Eco->CountAliveCreatures(S.SpeciesId));
		if (History.Num() > 180) { History.RemoveAt(0); } // 6 minutes simulees
	}
}

void AGaiaHUD::DrawPopulationGraph(float X, float Y, float W, float H)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaEvolutionManager* Evo = Eco ? Eco->GetEvolutionManager() : nullptr;
	if (!Evo)
	{
		return;
	}
	DrawPanel(X, Y, W, H);
	DrawText(TEXT("Populations au fil du temps (proies / predateurs)"), TitleColor, X + 10.f, Y + 6.f, SmallFont());
	const float GX = X + 36.f, GY = Y + 28.f, GW = W - 50.f, GH = H - 58.f;
	DrawLine(GX, GY + GH, GX + GW, GY + GH, DimColor, 1.f);
	DrawLine(GX, GY, GX, GY + GH, DimColor, 1.f);

	int32 MaxCount = 5, MaxSamples = 2;
	for (const TPair<FName, TArray<int32>>& Pair : PopulationHistory)
	{
		MaxSamples = FMath::Max(MaxSamples, Pair.Value.Num());
		for (const int32 V : Pair.Value) { MaxCount = FMath::Max(MaxCount, V); }
	}
	DrawText(FString::FromInt(MaxCount), DimColor, X + 8.f, GY - 6.f, SmallFont());
	DrawText(TEXT("0"), DimColor, X + 22.f, GY + GH - 8.f, SmallFont());
	DrawText(FString::Printf(TEXT("-%s"), *FormatTime((MaxSamples - 1) * PopulationSampleInterval)), DimColor, GX, GY + GH + 2.f, SmallFont());
	DrawText(TEXT("maintenant"), DimColor, GX + GW - 64.f, GY + GH + 2.f, SmallFont());

	float LegendX = X + 110.f;
	for (const FGaiaSpeciesConfig& S : Evo->Species)
	{
		const TArray<int32>* History = PopulationHistory.Find(S.SpeciesId);
		const FLinearColor Color = SpeciesColor(S.SpeciesId);
		if (History && History->Num() > 1)
		{
			const int32 N = History->Num();
			for (int32 i = 1; i < N; ++i)
			{
				const float X0 = GX + GW * (static_cast<float>(MaxSamples - N + i - 1) / (MaxSamples - 1));
				const float X1 = GX + GW * (static_cast<float>(MaxSamples - N + i) / (MaxSamples - 1));
				const float Y0 = GY + GH * (1.f - static_cast<float>((*History)[i - 1]) / MaxCount);
				const float Y1 = GY + GH * (1.f - static_cast<float>((*History)[i]) / MaxCount);
				DrawLine(X0, Y0, X1, Y1, Color, 2.f);
			}
		}
		DrawText(S.SpeciesId.ToString(), Color, LegendX, Y + H - 18.f, SmallFont());
		LegendX += 90.f;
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
	DrawText(TEXT("Fitness moyenne par generation (algorithme genetique)"), TitleColor, X + 10.f, Y + 6.f, SmallFont());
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
	DrawText(FString::Printf(TEXT("%.0f"), MaxFit), DimColor, X + 6.f, GY - 6.f, SmallFont());
	DrawText(TEXT("0"), DimColor, X + 22.f, GY + GH - 8.f, SmallFont());
	DrawText(FString::Printf(TEXT("gen %d"), MaxGen), DimColor, GX + GW - 40.f, GY + GH + 2.f, SmallFont());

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
		DrawText(Legend, Color, LegendX, LegendY, SmallFont());
		float TW, TH;
		GetTextSize(Legend, TW, TH, SmallFont());
		LegendX += TW + 16.f;
		if (LegendX > X + W - 120.f) { LegendX = X + 10.f; LegendY += 14.f; }
	}
}

void AGaiaHUD::DrawTraitsPanel(float X, float Y, float W)
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaEvolutionManager* Evo = Eco ? Eco->GetEvolutionManager() : nullptr;
	if (!Evo)
	{
		return;
	}
	const float H = 40.f + 18.f * Evo->Species.Num();
	DrawPanel(X, Y, W, H);
	DrawText(TEXT("EVOLUTION DES TRAITS (moyenne des vivants, ecart depuis le debut)"), TitleColor, X + 10.f, Y + 7.f, SmallFont());
	float LY = Y + 28.f;
	for (const FGaiaSpeciesConfig& S : Evo->Species)
	{
		FVector4 Sum(0.f, 0.f, 0.f, 0.f);
		int32 Count = 0, MaxGen = 0;
		for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
		{
			const AGaiaCreature* C = Ptr.Get();
			if (!C || C->IsDead() || C->SpeciesId != S.SpeciesId) { continue; }
			Sum += FVector4(C->Genome.Size, C->Genome.Speed, C->Genome.Aggression, C->Genome.Perception);
			MaxGen = FMath::Max(MaxGen, C->Genome.Generation);
			++Count;
		}
		const FLinearColor Color = SpeciesColor(S.SpeciesId);
		if (Count == 0)
		{
			DrawText(FString::Printf(TEXT("%s : eteinte pour l'instant"), *S.SpeciesId.ToString()), Color * 0.7f, X + 10.f, LY, SmallFont());
			LY += 18.f;
			continue;
		}
		const FVector4 Avg = Sum * (1.f / static_cast<float>(Count));
		const FVector4& Base = TraitBaseline.FindOrAdd(S.SpeciesId, Avg);
		DrawText(FString::Printf(TEXT("%-8s G%-3d taille %.2f (%s)   vitesse %.2f (%s)   agressivite %.2f (%s)   perception %.2f (%s)"),
			*S.SpeciesId.ToString(), MaxGen, Avg.X, *SignedPercent(Avg.X, Base.X), Avg.Y, *SignedPercent(Avg.Y, Base.Y),
			Avg.Z, *SignedPercent(Avg.Z, Base.Z), Avg.W, *SignedPercent(Avg.W, Base.W)), Color, X + 10.f, LY, SmallFont());
		LY += 18.f;
	}
}
