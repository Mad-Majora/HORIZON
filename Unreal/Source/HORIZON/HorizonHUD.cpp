#include "HorizonHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWalker.h"

void AHorizonHUD::Line(const FString& Text, float Y, const FLinearColor& Color, float Size)
{
	UFont* Font = GEngine->GetMediumFont();
	float Width = 0.f, Height = 0.f;
	GetTextSize(Text, Width, Height, Font, Size);
	const float X = (Canvas->ClipX - Width) / 2.f;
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
		Line(TEXT("E greet   1 themselves   2 work   3 family   4 feelings   5 news   6 dreams   7 town   8 goodbye"), H * 0.6f + 58.f * Unit, Dim, 1.f * Unit);
	}

	// Breaks text into lines of about 80 letters.
	auto Tell = [&](const FString& Text, float Y, const FLinearColor& Color)
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		FString Row;
		for (const FString& Word : Words)
		{
			if (Row.Len() + Word.Len() > 80) { Line(Row, Y, Color, 1.5f * Unit); Y += 32.f * Unit; Row.Reset(); }
			Row += (Row.IsEmpty() ? TEXT("") : TEXT(" ")) + Word;
		}
		if (!Row.IsEmpty()) { Line(Row, Y, Color, 1.5f * Unit); }
	};
	Tell(Walker->GetHeard(), H * 0.72f, FLinearColor::White);
	if (!Walker->GetThreat().IsEmpty())
	{
		Tell(Walker->GetThreat(), H * 0.2f, FLinearColor(1.f, 0.75f, 0.5f));
		Line(TEXT("1 fight   2 run   3 hide   4 throw it food"), H * 0.2f + 100.f * Unit, Pale, 1.2f * Unit);
	}

	Line(TEXT("WASD walk   Shift run   Space jump   E use, lift or climb   Click throw   F lantern   hold T to hurry time"), H - 40.f * Unit, Dim, 1.f * Unit);
}
