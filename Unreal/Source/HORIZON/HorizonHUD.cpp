#include "HorizonHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "HorizonBeasts.h"
#include "HorizonClimb.h"
#include "HorizonHosts.h"
#include "HorizonCompany.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"
#include "HorizonWork.h"

void AHorizonHUD::Line(const FString& Text, float Y, const FLinearColor& Color, float Size, float Left)
{
	UFont* Font = GEngine->GetMediumFont();
	float Width = 0.f, Height = 0.f;
	GetTextSize(Text, Width, Height, Font, Size);
	const float X = Left >= 0.f ? Left : (Canvas->ClipX - Width) / 2.f;
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.8f), X + 1.5f, Y + 1.5f, Font, Size);
	DrawText(Text, Color, X, Y, Font, Size);
}

void AHorizonHUD::DrawHUD()
{
	Super::DrawHUD();
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const AHorizonWalker* Walker = Cast<AHorizonWalker>(GetOwningPawn());
	if (!Canvas || !Sim || !Sim->HasTown() || !Walker) { return; }
	const float Unit = Canvas->ClipY / 1080.f, H = Canvas->ClipY;
	const FLinearColor Pale(0.95f, 0.9f, 0.8f), Dim(0.7f, 0.68f, 0.62f);

	const int32 Minute = FMath::FloorToInt32(Sim->GetHour() * 60.f);
	Line(FString::Printf(TEXT("%s   %02d:%02d"), *Sim->GetWhereabouts(), Minute / 60, Minute % 60), 24.f * Unit, Pale, 1.4f * Unit);
	Line(TEXT("+"), H / 2.f - 10.f * Unit, Dim, 1.2f * Unit);

	if (Walker->GetFacing() >= 0)
	{
		const FHorizonResident Who = Sim->GetResident(Walker->GetFacing());
		Line(FString::Printf(TEXT("%s, %s"), *Who.Name, *Who.Job), H * 0.6f, Pale, 1.5f * Unit);
		Line(Who.Doing, H * 0.6f + 30.f * Unit, Dim, 1.2f * Unit);
		Line(Walker->GetPage() < 0 ? TEXT("E greet   Tab talk, help, court or quarrel") : TEXT("Tab next page"), H * 0.6f + 58.f * Unit, Dim, 1.f * Unit);
	}

	else if (FString Rank, Use; Walker->GetHosts() && Walker->GetSoldier() >= 0 && Walker->GetHosts()->GetSoldier(Walker->GetSoldier(), Rank, Use))
	{
		Line(Rank, H * 0.6f, Pale, 1.5f * Unit);
		Line(TEXT("E ") + Use, H * 0.6f + 30.f * Unit, Dim, 1.f * Unit);
	}
	else if (FString Fellow, Help; Walker->GetCompany() && Walker->GetFellow() >= 0 && Walker->GetCompany()->Get(Walker->GetFellow(), Fellow, Help))
	{
		Line(Fellow, H * 0.6f, Pale, 1.5f * Unit);
		Line(TEXT("E ") + Help, H * 0.6f + 30.f * Unit, Dim, 1.f * Unit);
	}
	else if (FString Name, Deed; Walker->GetPet() >= 0 && Sim->GetPet(Walker->GetPet(), Name, Deed))
	{
		Line(Name, H * 0.6f, Pale, 1.5f * Unit);
		Line(TEXT("E ") + Deed, H * 0.6f + 30.f * Unit, Dim, 1.f * Unit);
	}

	// Breaks text into lines of about 80 letters.
	auto Tell = [&](const FString& Text, float Y, const FLinearColor& Color, int32 Wide = 80, float Left = -1.f, float Size = 1.5f)
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		FString Row;
		for (const FString& Word : Words)
		{
			if (Row.Len() + Word.Len() > Wide) { Line(Row, Y, Color, Size * Unit, Left); Y += Size * 21.f * Unit; Row.Reset(); }
			Row += (Row.IsEmpty() ? TEXT("") : TEXT(" ")) + Word;
		}
		if (!Row.IsEmpty()) { Line(Row, Y, Color, Size * Unit, Left); Y += Size * 21.f * Unit; }
		return Y;
	};
	const TArray<FHorizonSheet>& Pages = Walker->GetPages();
	if (Pages.IsValidIndex(Walker->GetPage()))
	{
		const FHorizonSheet& Sheet = Pages[Walker->GetPage()];
		const float Left = 60.f * Unit;
		float Y = H * 0.22f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), Left - 24.f * Unit, Y - 20.f * Unit, 560.f * Unit, 520.f * Unit);
		Line(Sheet.Title, Y, Pale, 1.7f * Unit, Left);
		Y += 42.f * Unit;
		if (!Sheet.Note.IsEmpty()) { Y = Tell(Sheet.Note, Y, Dim, 52, Left, 1.2f) + 10.f * Unit; }
		for (int32 I = 0; I < Sheet.Labels.Num(); ++I)
		{
			Line(FString::Printf(TEXT("%d   %s"), I + 1, *Sheet.Labels[I]), Y, Sheet.Dark[I] ? FLinearColor(1.f, 0.55f, 0.42f) : FLinearColor::White, 1.35f * Unit, Left);
			Y += 34.f * Unit;
		}
		Line(FString::Printf(TEXT("Page %d of %d   Tab for the next, Q to go back"), Walker->GetPage() + 1, Pages.Num()), Y + 12.f * Unit, Dim, 1.f * Unit, Left);
	}
	if (!Walker->GetAtHand().IsEmpty() && Walker->GetPage() < 0) { Line(TEXT("E   ") + Walker->GetAtHand(), H * 0.6f, Pale, 1.4f * Unit); }
	if (const AHorizonWork* Work = Walker->GetWork(); Work && Walker->GetPage() < 0)
	{
		const hz::labour::Bout& Bout = Work->GetBout();
		if (Work->IsBusy())
		{
			// A bar with the right stretch marked on it, and a light for every stroke.
			const bool bHold = Bout.step.move == hz::labour::Move::Hold;
			const float Wide = 420.f * Unit, Tall = 16.f * Unit, Left = (Canvas->ClipX - Wide) / 2.f, Top = H * 0.63f;
			float Low = 0.f, High = 0.f;
			Work->GetAim(Low, High);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 4.f * Unit, Top - 4.f * Unit, Wide + 8.f * Unit, Tall + 8.f * Unit);
			if (bHold) { DrawRect(FLinearColor(0.85f, 0.45f, 0.15f, 0.8f), Left, Top, Wide * Work->GetMark(), Tall); }
			DrawRect(FLinearColor(0.95f, 0.8f, 0.45f, 0.55f), Left + Wide * Low, Top, Wide * (High - Low), Tall);
			DrawRect(FLinearColor::White, Left + Wide * Work->GetMark() - 2.f * Unit, Top - 6.f * Unit, 4.f * Unit, Tall + 12.f * Unit);
			for (int32 I = 0; I < Bout.step.times; ++I)
			{
				DrawRect(I < Bout.done ? FLinearColor(1.f, 0.75f, 0.35f, 0.9f) : FLinearColor(1.f, 1.f, 1.f, 0.2f), Canvas->ClipX / 2.f + (I - (Bout.step.times - 1) / 2.f) * 22.f * Unit - 6.f * Unit, Top + 32.f * Unit, 12.f * Unit, 12.f * Unit);
			}
			Line(Work->GetPrompt(), Top - 46.f * Unit, Pale, 1.4f * Unit);
			Line(bHold ? TEXT("Hold E, and let go inside the light part") : TEXT("E as the mark crosses the light part"), Top + 54.f * Unit, Dim, 1.1f * Unit);
		}
		else if (!Work->GetPrompt().IsEmpty() && Walker->GetFacing() < 0) { Line(TEXT("E   ") + Work->GetPrompt(), H * 0.6f, Pale, 1.4f * Unit); }
		else if (!Work->GetNext().IsEmpty()) { Line(Work->GetNext(), 60.f * Unit, FLinearColor(1.f, 0.8f, 0.5f), 1.3f * Unit); }
	}
	if (FString What, Ways; Walker->GetPage() < 0 && Walker->GetHolding().Split(TEXT("\n"), &What, &Ways))
	{
		Line(What, H * 0.84f, Pale, 1.3f * Unit);
		Line(Ways, H * 0.84f + 28.f * Unit, Dim, 1.f * Unit);
	}
	if (const UHorizonClimb* Climb = Walker->GetClimb(); Climb->IsHolding())
	{
		// How much longer their hands will hold.
		const float Wide = 220.f * Unit, Left = (Canvas->ClipX - Wide) / 2.f, Top = H * 0.58f, Grip = Climb->GetGrip();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), Left - 3.f * Unit, Top - 3.f * Unit, Wide + 6.f * Unit, 14.f * Unit);
		DrawRect(Grip < 0.25f ? FLinearColor(1.f, 0.4f, 0.25f, 0.9f) : FLinearColor(0.95f, 0.85f, 0.6f, 0.85f), Left, Top, Wide * Grip, 8.f * Unit);
		Line(TEXT("W climb   S climb down   Space jump off"), Top + 18.f * Unit, Dim, 1.f * Unit);
	}
	const AHorizonBeasts* Beasts = Walker->GetBeasts();
	const bool bByHand = Beasts && Beasts->IsFighting();
	if (bByHand && Walker->GetPage() < 0) { Line(Beasts->GetOrders(), 62.f * Unit, FLinearColor(1.f, 0.8f, 0.5f), 1.2f * Unit); }
	if (!bByHand && Walker->GetPage() < 0 && Walker->GetThreat().IsEmpty()) { Line(Sim->GetTrailText(), 92.f * Unit, FLinearColor(0.8f, 0.85f, 0.6f), 1.15f * Unit); }
	if (const AHorizonHosts* Hosts = Walker->GetHosts())
	{
		if (!Hosts->GetOrders().IsEmpty() && Walker->GetPage() < 0) { Line(Hosts->GetOrders(), 62.f * Unit, FLinearColor(1.f, 0.8f, 0.5f), 1.2f * Unit); }
		if (const float Done = Hosts->GetTending(); Done >= 0.f)
		{
			const float Wide = 220.f * Unit, Left = (Canvas->ClipX - Wide) / 2.f, Top = H * 0.56f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), Left - 3.f * Unit, Top - 3.f * Unit, Wide + 6.f * Unit, 14.f * Unit);
			DrawRect(FLinearColor(0.95f, 0.85f, 0.6f, 0.85f), Left, Top, Wide * Done, 8.f * Unit);
		}
		if (const float Hurt = Sim->GetInjury(); Hurt > 0.1f && (Hosts->IsArmed() || (Beasts && Beasts->IsFighting()))) { Line(Hurt > 0.5f ? TEXT("You are badly hurt") : TEXT("You are hurt"), H * 0.9f, FLinearColor(1.f, 0.45f, 0.35f), 1.2f * Unit); }
	}
	Tell(Walker->GetHeard(), H * 0.72f, FLinearColor::White);
	if (bByHand)
	{
		// What it is, for as long as it takes to read. After that there is no time for reading.
		if (Beasts->GetAge() < (Beasts->IsPeople() ? 11.f : 7.f)) { Tell(Beasts->IsPeople() ? Beasts->GetDare() : Walker->GetThreat(), H * 0.2f, FLinearColor(1.f, 0.75f, 0.5f)); }
		const TArray<FString> Names = Sim->GetNamesKnown();
		FString Say;
		for (int32 I = 0; I < Names.Num(); ++I) { Say += FString::Printf(TEXT("%s%d say \"%s\""), I ? TEXT("   ") : TEXT(""), I + 5, *Names[I]); }
		if (!Say.IsEmpty()) { Line(Say, 92.f * Unit, Pale, 1.1f * Unit); }
	}
	else if (!Walker->GetThreat().IsEmpty())
	{
		Tell(Walker->GetThreat(), H * 0.2f, FLinearColor(1.f, 0.75f, 0.5f));
		FString Ways = TEXT("1 fight   2 run   3 hide   4 throw it food");
		const TArray<FString> Names = Sim->GetNamesKnown();
		for (int32 I = 0; I < Names.Num(); ++I) { Ways += FString::Printf(TEXT("   %d say \"%s\""), I + 5, *Names[I]); }
		Tell(Ways, H * 0.2f + 100.f * Unit, Pale, 110, -1.f, 1.2f);
	}

	Line(TEXT("WASD walk   Shift run   Space jump, hold to climb   E use, lift or climb   Click throw or strike   F lantern   Tab things to do   T hurry time   M sound   F5 save   F9 load"), H - 40.f * Unit, Dim, 1.f * Unit);
}
