#include "HorizonTownSubsystem.h"

#include "Engine/World.h"
#include "Stats/Stats.h"
#include "horizon/town.h"

// The generated code destroys the TUniquePtr<hz::Town>, so it has to be compiled here, where Town is a complete type.
#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonTownSubsystem)

namespace
{
FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
bool IsPerson(const hz::Town& T, int32 Id) { return Id >= 0 && Id < static_cast<int32>(T.people().size()); }
FVector ToUnreal(const hz::PersonView& V) { return FVector(V.pos.x * 100.0, V.pos.y * 100.0, V.indoors ? V.floor * static_cast<double>(UHorizonTownSubsystem::FloorHeight) : -static_cast<double>(UHorizonTownSubsystem::StreetDrop)); }
}

UHorizonTownSubsystem::UHorizonTownSubsystem() = default;
UHorizonTownSubsystem::~UHorizonTownSubsystem() = default;

void UHorizonTownSubsystem::CreateTown(int64 Seed, bool bPeopleAge)
{
	hz::TownConfig Config;
	Config.seed = static_cast<uint64_t>(Seed);
	Config.aging = bPeopleAge;
	Config.walkMetresPerMinute = WalkPace();
	Town = MakeUnique<hz::Town>(Config);
	Town->addPlayer("Traveller", "");
	Town->advance(hz::hm(8));
	Fraction = 0.0;
	PlayerPlace = -1;
	FVector Feet;
	FRotator Facing;
	if (GetStart(Feet, Facing)) { PlacePlayer(Feet); }
	SettleGround();
}

bool UHorizonTownSubsystem::HasTown() const { return Town.IsValid(); }
FString UHorizonTownSubsystem::GetTownName() const { return Town ? ToF(Town->name()) : FString(); }
float UHorizonTownSubsystem::GetHour() const { return Town ? static_cast<float>((static_cast<double>(Town->now() % hz::kDay) + Fraction) / 60.0) : 0.f; }
FHorizonWeather UHorizonTownSubsystem::GetWeather() const
{
	FHorizonWeather Out;
	if (Forced) { return *Forced; }
	if (!Town) { return Out; }
	const hz::Weather& W = Town->weather();
	Out.Rain = FMath::Clamp(W.rain, 0.f, 1.f);
	Out.Cloud = FMath::Clamp(W.cloud, 0.f, 1.f);
	Out.Wind = FMath::Clamp(W.wind, 0.f, 1.f);
	Out.bSnow = W.snow;
	Out.Temperature = W.temperature;
	return Out;
}

FVector UHorizonTownSubsystem::GetWind() const
{
	const float Time = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;
	// From a light air to a gale, softened because houses shelter the streets.
	const float Speed = 60.f + 900.f * FMath::Pow(GetWeather().Wind, 1.6f);
	const float Gust = 1.f + 0.45f * FMath::PerlinNoise1D(Time * 0.23f) + 0.25f * FMath::PerlinNoise1D(Time * 0.9f + 40.f);
	const float Veer = 35.f + 50.f * FMath::PerlinNoise1D(Time * 0.02f + 7.3f);
	return FRotator(0, Veer, 0).Vector() * (Speed * Gust);
}

void UHorizonTownSubsystem::ForceWeather(const FHorizonWeather& Weather)
{
	Forced = Weather;
	SettleGround();
}

// As if today's weather had lasted for hours.
void UHorizonTownSubsystem::SettleGround()
{
	const FHorizonWeather Now = GetWeather();
	GroundWet = Now.Rain > 0.f && !Now.bSnow ? FMath::Min(1.f, 0.4f + Now.Rain) : 0.f;
	SnowCover = Now.Rain > 0.f && Now.bSnow ? FMath::Min(1.f, 0.3f + Now.Rain) : 0.f;
}

void UHorizonTownSubsystem::WeatherGround(float Hours)
{
	const FHorizonWeather Now = GetWeather();
	const float Warmth = FMath::Max(0.f, Now.Temperature);
	if (Now.Rain > 0.f && Now.bSnow) { SnowCover += Now.Rain * 0.3f * Hours; }
	else if (Now.Rain > 0.f) { GroundWet += Now.Rain * 4.f * Hours; SnowCover -= Now.Rain * 0.3f * Hours; }
	else { GroundWet -= (0.08f + 0.012f * Warmth + 0.15f * Now.Wind) * Hours; }
	const float Melt = FMath::Min(FMath::Max(0.f, SnowCover), 0.02f * Warmth * Hours);
	SnowCover = FMath::Clamp(SnowCover - Melt, 0.f, 1.f);
	GroundWet = FMath::Clamp(GroundWet + Melt * 2.f, 0.f, 1.f);
}

bool UHorizonTownSubsystem::GetStart(FVector& OutFeet, FRotator& OutFacing) const
{
	if (!Town) { return false; }
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.kind != hz::PlaceKind::Tavern) { continue; }
		for (const hz::Door& D : Pl.doors)
		{
			if (D.b != -1) { continue; }
			const FVector Outward = Pl.facing == 0 ? FVector(0, 1, 0) : Pl.facing == 1 ? FVector(-1, 0, 0) : Pl.facing == 2 ? FVector(0, -1, 0) : FVector(1, 0, 0);
			OutFeet = FVector(D.x * 100.0, D.y * 100.0, -StreetDrop) + Outward * 300.0;
			OutFacing = (-Outward).Rotation();
			return true;
		}
	}
	return false;
}

void UHorizonTownSubsystem::PlacePlayer(const FVector& Feet)
{
	if (!Town) { return; }
	const double X = Feet.X / 100.0, Y = Feet.Y / 100.0;
	hz::Id Best = hz::None;
	double Nearest = TNumericLimits<double>::Max();
	for (const hz::Place& Pl : Town->places())
	{
		if (!Pl.built) { continue; }
		auto Consider = [&](double Left, double Top, double W, double D)
		{
			const double Away = FMath::Max3(Left - X, X - Left - W, 0.0) + FMath::Max3(Top - Y, Y - Top - D, 0.0);
			if (Away < Nearest) { Nearest = Away; Best = Pl.id; }
		};
		if (Pl.outdoor) { Consider(Pl.tx * hz::kTile, Pl.ty * hz::kTile, Pl.tw * hz::kTile, Pl.th * hz::kTile); }
		else { for (const hz::Room& R : Pl.rooms) { Consider(R.x, R.y, R.w, R.h); } }
	}
	if (Best != hz::None && (Best != PlayerPlace || !Town->playerIsPlaced()) && Town->placePlayer(Best)) { PlayerPlace = Best; }
}

FString UHorizonTownSubsystem::GetPlayerPlace() const
{
	return Town && PlayerPlace >= 0 && PlayerPlace < static_cast<int32>(Town->places().size()) ? ToF(Town->places()[static_cast<size_t>(PlayerPlace)].name) : FString();
}

int32 UHorizonTownSubsystem::FindResident(const FVector& Eye, const FVector& Direction, float Range) const
{
	TArray<int32> Ids;
	TArray<FVector> Where;
	GetResidentLocations(Ids, Where);
	int32 Best = -1;
	double BestDot = 0.9;  // about 25 degrees off centre
	for (int32 I = 0; I < Ids.Num(); ++I)
	{
		const FVector To = Where[I] + FVector(0, 0, 140) - Eye;
		const double Dot = To.GetSafeNormal() | Direction;
		if (To.Size() < Range && Dot > BestDot) { BestDot = Dot; Best = Ids[I]; }
	}
	return Best;
}

bool UHorizonTownSubsystem::FindStairs(const FVector& Feet, bool bUp, FVector& OutFeet) const
{
	if (!Town) { return false; }
	const int32 Floor = FMath::RoundToInt32(Feet.Z / FloorHeight);
	bool bFound = false;
	for (const hz::Place& Pl : Town->places())
	{
		for (const hz::Stair& S : Pl.stairs)
		{
			const bool bFromBelow = S.lowerFloor == Floor, bFromAbove = S.lowerFloor + 1 == Floor;
			if (!(bFromBelow || bFromAbove) || FVector2D::Distance(FVector2D(Feet.X, Feet.Y), FVector2D(S.x * 100.0, S.y * 100.0)) > 160.0) { continue; }
			if (bFound && bFromBelow != bUp) { continue; }
			OutFeet = FVector(S.x * 100.0, S.y * 100.0, (bFromBelow ? S.lowerFloor + 1 : S.lowerFloor) * static_cast<double>(FloorHeight));
			bFound = true;
		}
	}
	return bFound;
}

void UHorizonTownSubsystem::Ignite(const FVector& Near)
{
	if (!Town) { return; }
	hz::Id Best = hz::None;
	double Nearest = TNumericLimits<double>::Max();
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.outdoor || !Pl.built) { continue; }
		const FVector2D Middle((Pl.tx + Pl.tw / 2.0) * hz::kTile * 100.0, (Pl.ty + Pl.th / 2.0) * hz::kTile * 100.0);
		const double Away = FVector2D::DistSquared(Middle, FVector2D(Near));
		if (Away < Nearest) { Nearest = Away; Best = Pl.id; }
	}
	if (Best != hz::None) { Town->igniteBuilding(Best); }
}

void UHorizonTownSubsystem::SkipDays(int32 Days) { if (Town && Days > 0) { Town->advance(Days * hz::kDay); SettleGround(); } }
void UHorizonTownSubsystem::SkipToHour(float Hour)
{
	if (!Town) { return; }
	const int32 Minutes = hz::minutesUntil(static_cast<int>(Town->now() % hz::kDay), FMath::RoundToInt32(Hour * 60.f) % hz::kDay);
	Town->advance(Minutes);
	WeatherGround(static_cast<float>(Minutes) / 60.f);
}

int32 UHorizonTownSubsystem::GetResidentCount() const { return Town ? static_cast<int32>(Town->people().size()) : 0; }

FHorizonResident UHorizonTownSubsystem::GetResident(int32 Id) const
{
	FHorizonResident Out;
	if (!Town || !IsPerson(*Town, Id)) { return Out; }
	const hz::Person& P = Town->people()[static_cast<size_t>(Id)];
	const hz::PersonView V = Town->view(Id, static_cast<double>(Town->now()) + Fraction);
	Out.Id = Id;
	Out.Name = ToF(Town->fullName(Id));
	Out.Age = Town->age(P);
	Out.Job = ToF(Town->jobTitle(P));
	Out.Doing = ToF(Town->activityText(P));
	Out.Reason = ToF(Town->reasonText(P));
	Out.Personality = ToF(Town->personality(P));
	Out.Mood = P.mood;
	Out.Location = ToUnreal(V);
	Out.bWalking = V.walking;
	Out.bAsleep = !V.walking && P.act.kind == hz::Act::Sleep;
	return Out;
}

void UHorizonTownSubsystem::GetResidentLocations(TArray<int32>& OutIds, TArray<FVector>& OutLocations) const
{
	OutIds.Reset();
	OutLocations.Reset();
	if (!Town) { return; }
	const double T = static_cast<double>(Town->now()) + Fraction;
	for (const hz::Person& P : Town->people())
	{
		if (!P.alive || !P.inTown || P.player) { continue; }
		OutIds.Add(P.id);
		OutLocations.Add(ToUnreal(Town->view(P.id, T)));
	}
}

FString UHorizonTownSubsystem::Talk(int32 Id, EHorizonTopic Topic, int32 About)
{
	return Town && IsPerson(*Town, Id) ? ToF(Town->talk(Id, static_cast<hz::Topic>(Topic), About)) : FString();
}

FString UHorizonTownSubsystem::DoDeed(EHorizonDeed Deed, int32 Target, int32 About, int32 Coins)
{
	return Town ? ToF(Town->deed(static_cast<hz::Deed>(Deed), Target, About, Coins).text) : FString();
}

TArray<FString> UHorizonTownSubsystem::GetChronicle(int32 Max) const
{
	TArray<FString> Out;
	if (!Town) { return Out; }
	const std::vector<hz::Event>& Events = Town->events();
	for (size_t I = Events.size(); I-- > 0 && Out.Num() < Max;)
	{
		if (Events[I].weight >= 1) { Out.Add(ToF(Town->describe(Events[I]))); }
	}
	return Out;
}

void UHorizonTownSubsystem::SaveTown(TArray<uint8>& OutBytes) const
{
	OutBytes.Reset();
	if (!Town) { return; }
	const std::vector<uint8_t> Bytes = Town->save();
	OutBytes.Append(Bytes.data(), static_cast<int32>(Bytes.size()));
}

bool UHorizonTownSubsystem::LoadTown(const TArray<uint8>& Bytes)
{
	TUniquePtr<hz::Town> Loaded = MakeUnique<hz::Town>();
	if (!Loaded->load(std::vector<uint8_t>(Bytes.GetData(), Bytes.GetData() + Bytes.Num()))) { return false; }
	Town = MoveTemp(Loaded);
	PlayerPlace = -1;
	if (!FMath::IsNearlyEqual(Town->walkMetresPerMinute(), WalkPace())) { Town->setWalkMetresPerMinute(WalkPace()); }  // the day length may have changed since
	Fraction = 0.0;
	SettleGround();
	return true;
}

void UHorizonTownSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	MinutesPerSecond = 1440.f / (FMath::Max(0.05f, HoursPerDay) * 3600.f);
}

float UHorizonTownSubsystem::WalkPace() const
{
	const float Pace = WalkSpeed / 100.f * FMath::Max(0.05f, HoursPerDay) * 3600.f / 1440.f;
	return FMath::Clamp(Pace, 4.f, 200.f);  // the range the simulation accepts
}

void UHorizonTownSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Town) { return; }
	Fraction += static_cast<double>(DeltaTime) * FMath::Max(0.f, MinutesPerSecond);
	const int32 Whole = FMath::Min(FMath::FloorToInt32(Fraction), 240);  // never let one frame run away
	if (Whole > 0)
	{
		Town->advance(Whole);
		Fraction = FMath::Frac(Fraction);
		WeatherGround(static_cast<float>(Whole) / 60.f);
	}
}

TStatId UHorizonTownSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHorizonTownSubsystem, STATGROUP_Tickables);
}
