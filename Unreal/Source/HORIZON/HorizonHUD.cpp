#include "HorizonHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"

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
	Tell(Walker->GetHeard(), H * 0.72f, FLinearColor::White);
	if (!Walker->GetThreat().IsEmpty())
	{
		Tell(Walker->GetThreat(), H * 0.2f, FLinearColor(1.f, 0.75f, 0.5f));
		FString Ways = TEXT("1 fight   2 run   3 hide   4 throw it food");
		const TArray<FString> Names = Sim->GetNamesKnown();
		for (int32 I = 0; I < Names.Num(); ++I) { Ways += FString::Printf(TEXT("   %d say \"%s\""), I + 5, *Names[I]); }
		Tell(Ways, H * 0.2f + 100.f * Unit, Pale, 110, -1.f, 1.2f);
	}

	Line(TEXT("WASD walk   Shift run   Space jump   E use, lift or climb   Click throw   F lantern   Tab things to do   T hurry time   F5 save   F9 load"), H - 40.f * Unit, Dim, 1.f * Unit);
}
