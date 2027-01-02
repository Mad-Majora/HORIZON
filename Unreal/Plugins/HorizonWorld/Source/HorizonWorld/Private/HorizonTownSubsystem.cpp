#include "HorizonTownSubsystem.h"

#include "Algo/BinarySearch.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonPlants.h"
#include "HorizonClue.h"
#include "HorizonCourt.h"
#include "HorizonDepths.h"
#include "HorizonDoings.h"
#include "HorizonFeast.h"
#include "HorizonTrail.h"
#include "Stats/Stats.h"
#include "horizon/justice.h"
#include "horizon/region.h"

struct UHorizonTownSubsystem::FGlance
{
	double When = -1.0, Seconds = 0.0;
	int64 Changes = -1;
	TArray<FHorizonStanding> People;
	// At a festival: whose place is whose, and how far everybody is from where they would be otherwise.
	std::vector<hz::figure::V3> Room;
	TMap<int32, int32> Places;
	// And at a trial, which starts again with every session.
	hz::court::Room Court;
	int64 Session = -1;
	TMap<int32, int32> Benches;
	TMap<int32, FVector> Aside;
};
struct UHorizonTownSubsystem::FOffered { std::vector<hz::Sheet> Sheets; hz::Bench Bench; };
struct UHorizonTownSubsystem::FFollowed { hz::trail::Trail Trail; hz::Vec2 Last; };  // and where the animals are, as of the last look

// The generated code destroys the TUniquePtr members, so it has to be compiled here, where their types are complete.
#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonTownSubsystem)

namespace
{
FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())).Replace(TEXT("  "), TEXT(" ")); }
bool IsPerson(const hz::Town& T, int32 Id) { return Id >= 0 && Id < static_cast<int32>(T.people().size()); }
FVector ToUnreal(const hz::PersonView& V) { return FVector(V.pos.x * 100.0, V.pos.y * 100.0, V.indoors ? V.floor * static_cast<double>(UHorizonTownSubsystem::FloorHeight) : -static_cast<double>(UHorizonTownSubsystem::StreetDrop)); }
}

UHorizonTownSubsystem::UHorizonTownSubsystem() = default;
UHorizonTownSubsystem::~UHorizonTownSubsystem() = default;

void UHorizonTownSubsystem::CreateTown(int64 Seed, bool bPeopleAge)
{
	hz::RegionConfig Config;
	Config.seed = static_cast<uint64_t>(Seed);
	Config.aging = bPeopleAge;
	Config.walkMetresPerMinute = WalkPace();
	Offered.Reset();
	Region = MakeUnique<hz::Region>(Config);
	Roads = -1;
	LayOut();
	Here = Home;
	Region->addPlayer(Home, "Traveller", "");
	Region->advance(hz::hm(8));
	Fraction = 0.0;
	PlayerPlace = -1;
	FVector Feet;
	FRotator Facing;
	if (GetStart(Feet, Facing)) { PlacePlayer(Feet); }
	SettleGround();
}

// The first market town is home. Everything else is measured from there.
void UHorizonTownSubsystem::LayOut()
{
	Glances.Reset();
	Home = 0;
	for (int32 I = 0; I < Region->size(); ++I)
	{
		if (Region->sites()[static_cast<size_t>(I)].kind == hz::SiteKind::Town) { Home = I; break; }
	}
	Lives = static_cast<int32>(Region->life().line.size());
	Scenes.Reset();
	Followed.Reset();
	Survey();
}

// Draws the map again when there is something new on it.
void UHorizonTownSubsystem::Survey()
{
	const hz::Site& Last = Region->sites().back();
	const int32 Now = static_cast<int32>(Region->roads().size()) * 1000003 + Last.x * 1009 + Last.y;
	if (Country && static_cast<int32>(Country->settlements.size()) == Region->size() && Roads == Now) { return; }
	if (Country) { ++Lay; }
	Roads = Now;
	Country = MakeUnique<hz::Country>(*Region, Home, FMath::Clamp(MetresPerCell, 60.f, 300.f));
}

int32 UHorizonTownSubsystem::GetPlot(const FVector& At) const
{
	const hz::Town* Town = GetTown();
	if (!Town) { return -1; }
	const FVector Spot = ToLocal(At) / 100.0;
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.built || Pl.outdoor || Pl.kind != hz::PlaceKind::House) { continue; }
		const double Left = Pl.tx * hz::kTile, Top = Pl.ty * hz::kTile;
		if (Spot.X > Left - 1.5 && Spot.Y > Top - 1.5 && Spot.X < Left + Pl.tw * hz::kTile + 1.5 && Spot.Y < Top + Pl.th * hz::kTile + 1.5) { return Pl.id; }
	}
	return -1;
}

hz::Town* UHorizonTownSubsystem::Local() const { return Region ? &Region->at(Here) : nullptr; }
const hz::Town* UHorizonTownSubsystem::GetTown(int32 Index) const { return Region && Index < Region->size() ? &Region->town(Index < 0 ? Here : Index) : nullptr; }
int32 UHorizonTownSubsystem::GetTownCount() const { return Region ? Region->size() : 0; }
bool UHorizonTownSubsystem::HasTown() const { return Region.IsValid(); }
FString UHorizonTownSubsystem::GetTownName() const { return Region ? ToF(Local()->name()) : FString(); }
double UHorizonTownSubsystem::GetMinutes() const { return Region ? static_cast<double>(Local()->now()) + Fraction : 0.0; }

FVector UHorizonTownSubsystem::GetTownOrigin(int32 Index) const
{
	if (!Country || Index < 0 || Index >= static_cast<int32>(Country->settlements.size())) { return FVector::ZeroVector; }
	const hz::Country::Settlement& S = Country->settlements[static_cast<size_t>(Index)];
	return FVector(S.x, S.y, S.level) * 100.0;
}

FString UHorizonTownSubsystem::GetWhereabouts() const
{
	if (IsInside())
	{
		const hz::Depths& W = Region->depths();
		return FString::Printf(TEXT("%s, %s"), *ToF(hz::hallName(W.delves[static_cast<size_t>(W.inside)].halls[static_cast<size_t>(W.at)].kind)), *ToF(Region->history().marks[static_cast<size_t>(W.inside)].name));
	}
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Body = Player ? Player->GetPawn() : nullptr;
	const int32 Mark = Body ? GetLandmark(Body->GetActorLocation()) : -1;
	if (Mark >= 0) { return ToF(Region->landmarks()[static_cast<size_t>(Mark)].name); }
	return Body && GetDistanceToTown(Body->GetActorLocation()) > 1000.f ? FString::Printf(TEXT("Near %s"), *GetTownName()) : GetTownName();
}

int32 UHorizonTownSubsystem::GetLandmark(const FVector& At) const
{
	if (!Region || !Country) { return -1; }
	for (size_t I = 0; I < Country->landmarks.size(); ++I)
	{
		const hz::Country::Landmark& L = Country->landmarks[I];
		if (FVector::DistSquared2D(At, FVector(L.x, L.y, 0.0) * 100.0) < FMath::Square((L.flat + 40.0) * 100.0)) { return static_cast<int32>(I); }
	}
	return -1;
}

float UHorizonTownSubsystem::GetDistanceToTown(const FVector& At) const { return Country ? Country->toSettlement(static_cast<float>(At.X / 100.0), static_cast<float>(At.Y / 100.0)) * 100.f : 0.f; }
float UHorizonTownSubsystem::GetMana() const { return ForcedMana ? *ForcedMana : Region ? Region->magic().mana / 100.f : 0.f; }

float UHorizonTownSubsystem::GetAutumn() const
{
	if (ForcedAutumn >= 0.f) { return ForcedAutumn; }
	if (!Region) { return 0.f; }
	const hz::Date Day = hz::dateOf(Region->now());
	const float Since = static_cast<float>(Day.dayOfYear - 2 * hz::kDaysPerSeason);  // days since autumn began
	return FMath::SmoothStep(-8.f, 24.f, Since) * (1.f - 0.5f * FMath::SmoothStep(70.f, 100.f, Since));
}
float UHorizonTownSubsystem::GetMeadowGlow(const FVector& Where) const { return Country ? Country->glow(static_cast<float>(Where.X / 100.0), static_cast<float>(Where.Y / 100.0)) : 0.f; }
float UHorizonTownSubsystem::GetTreeChance(const FVector& Where) const { return Country ? Country->trees(static_cast<float>(Where.X / 100.0), static_cast<float>(Where.Y / 100.0)) : 0.f; }

float UHorizonTownSubsystem::GetLandHeight(const FVector& At) const { return Country ? Country->height(static_cast<float>(At.X / 100.0), static_cast<float>(At.Y / 100.0)) * 100.f : 0.f; }
float UHorizonTownSubsystem::GetWaterHeight(const FVector& At) const
{
	if (!Country) { return -UE_BIG_NUMBER; }
	return Country->waterAt(static_cast<float>(At.X / 100.0), static_cast<float>(At.Y / 100.0)) * 100.f;
}

FVector UHorizonTownSubsystem::KeepInside(const FVector& At) const
{
	if (!Country) { return At; }
	const double Left = Country->left * 100.0, Top = Country->top * 100.0, Size = Country->size * 100.0;
	return FVector(FMath::Clamp(At.X, Left, Left + Size), FMath::Clamp(At.Y, Top, Top + Size), At.Z);
}

float UHorizonTownSubsystem::GetHour() const { return Region ? static_cast<float>(FMath::Fmod(GetMinutes(), static_cast<double>(hz::kDay)) / 60.0) : 0.f; }
FHorizonWeather UHorizonTownSubsystem::GetWeather() const
{
	FHorizonWeather Out;
	if (Forced) { return *Forced; }
	if (!Region) { return Out; }
	const hz::Weather& W = Local()->weather();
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
	const hz::Town* Town = GetTown(Home);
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

void UHorizonTownSubsystem::PlacePlayer(const FVector& Feet, bool bCareful)
{
	if (!Region) { return; }
	if (IsInside())
	{
		Attend();
		const FVector Spot = (Feet - GetHallOrigin()) / 100.0;
		const int32 To = Halls ? Halls->hallAt({ static_cast<float>(Spot.X), static_cast<float>(Spot.Y), static_cast<float>(Spot.Z) }) : -1;
		if (Move || To < 0 || To == Hall) { return; }
		++Changes;
		const bool bFacing = Region->depths().haunt >= 0 || Region->depths().band >= 0;
		const hz::DeedResult Told = bFacing && bByHand ? Region->deepSlip(To) : Region->step(To, bCareful);
		Region->sync();
		if (Told.ok && Region->depths().inside == Inside && Region->depths().at == To) { Hall = To; }
		else if (Region->depths().inside == Inside) { Hall = -1; }  // turned back at the threshold
		Attend();
		if (!Told.text.empty()) { Notice = ToF(Told.text); }
		return;
	}
	Doorstep = Feet;
	// The nearest settlement, but do not flutter between two that are as near.
	auto Away = [&](int32 I)
	{
		const hz::Country::Settlement& S = Country->settlements[static_cast<size_t>(I)];
		return FMath::Max(FMath::Max(S.x * 100.0 - Feet.X, Feet.X - (S.x + S.w) * 100.0), FMath::Max(S.y * 100.0 - Feet.Y, Feet.Y - (S.y + S.h) * 100.0));
	};
	int32 Next = Here;
	double Least = Away(Here) - 3000.0;
	for (int32 I = 0; I < GetTownCount(); ++I) { if (Away(I) < Least) { Least = Away(I); Next = I; } }
	if (Next != Here) { Here = Next; PlayerPlace = -1; }
	if (Away(Here) > 1500.0)
	{
		const hz::Vec2 Cell = Country->cell({ static_cast<float>(Feet.X / 100.0), static_cast<float>(Feet.Y / 100.0) });
		// Whoever walks up to an army outside a town has come to that town, as far as the war is concerned.
		if (Region->playerTown() != Here && Region->campaign().in(Here) && Away(Here) < 30000.0) { Region->placePlayer(Here); ++Changes; }
		Region->placeOutside(Cell);
		PlayerPlace = -1;
		return;
	}
	if (Region->playerTown() != Here || Region->playerOutside())
	{
		Notice = ToF(Region->placePlayer(Here).text);
		PlayerPlace = -1;
	}
	hz::Town* Town = Local();
	const FVector At = ToLocal(Feet);
	const double X = At.X / 100.0, Y = At.Y / 100.0;
	hz::Id Best = hz::None;
	double Nearest = TNumericLimits<double>::Max();
	for (const hz::Place& Pl : Town->places())
	{
		if (!Pl.built) { continue; }
		auto Consider = [&](double Left, double Top, double W, double D)
		{
			const double Far = FMath::Max3(Left - X, X - Left - W, 0.0) + FMath::Max3(Top - Y, Y - Top - D, 0.0);
			if (Far < Nearest) { Nearest = Far; Best = Pl.id; }
		};
		if (Pl.outdoor) { Consider(Pl.tx * hz::kTile, Pl.ty * hz::kTile, Pl.tw * hz::kTile, Pl.th * hz::kTile); }
		else { for (const hz::Room& R : Pl.rooms) { Consider(R.x, R.y, R.w, R.h); } }
	}
	if (Best != hz::None && (Best != PlayerPlace || !Town->playerIsPlaced()) && Town->placePlayer(Best)) { PlayerPlace = Best; }
}

FString UHorizonTownSubsystem::GetPlayerPlace() const
{
	const hz::Town* Town = GetTown();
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

bool UHorizonTownSubsystem::FindStairs(const FVector& InFeet, bool bUp, FVector& OutFeet) const
{
	if (IsInside())
	{
		if (!Halls) { return false; }
		const FVector Corner = GetHallOrigin(), Spot = (InFeet - Corner) / 100.0;
		const int32 At = Region->depths().at;
		for (const hz::depths::Steps& S : Halls->steps)
		{
			const bool bDown = S.upper == At;
			if ((!bDown && S.lower != At) || FVector2D::Distance(FVector2D(Spot.X, Spot.Y), FVector2D(S.top.x, S.top.y)) > 1.75) { continue; }
			const hz::figure::V3& To = bDown ? S.below : S.above;
			OutFeet = Corner + FVector(To.x, To.y, To.z) * 100.0;
			return true;
		}
		return false;
	}
	const hz::Town* Town = GetTown();
	if (!Town) { return false; }
	const FVector Origin = GetTownOrigin(Here), Feet = InFeet - Origin;
	const int32 Floor = FMath::RoundToInt32(Feet.Z / FloorHeight);
	bool bFound = false;
	for (const hz::Place& Pl : Town->places())
	{
		for (const hz::Stair& S : Pl.stairs)
		{
			const bool bFromBelow = S.lowerFloor == Floor, bFromAbove = S.lowerFloor + 1 == Floor;
			if (!(bFromBelow || bFromAbove) || FVector2D::Distance(FVector2D(Feet.X, Feet.Y), FVector2D(S.x * 100.0, S.y * 100.0)) > 160.0) { continue; }
			if (bFound && bFromBelow != bUp) { continue; }
			OutFeet = Origin + FVector(S.x * 100.0, S.y * 100.0, (bFromBelow ? S.lowerFloor + 1 : S.lowerFloor) * static_cast<double>(FloorHeight));
			bFound = true;
		}
	}
	return bFound;
}

void UHorizonTownSubsystem::Ignite(const FVector& Near)
{
	hz::Town* Town = Local();
	if (!Town) { return; }
	hz::Id Best = hz::None;
	double Nearest = TNumericLimits<double>::Max();
	for (const hz::Place& Pl : Town->places())
	{
		if (Pl.outdoor || !Pl.built) { continue; }
		const FVector2D Middle((Pl.tx + Pl.tw / 2.0) * hz::kTile * 100.0, (Pl.ty + Pl.th / 2.0) * hz::kTile * 100.0);
		const double Away = FVector2D::DistSquared(Middle, FVector2D(ToLocal(Near)));
		if (Away < Nearest) { Nearest = Away; Best = Pl.id; }
	}
	if (Best != hz::None) { Town->igniteBuilding(Best); ++Changes; }
}

void UHorizonTownSubsystem::SetAlight(int32 Place, bool bByPlayer)
{
	hz::Town* Town = Local();
	if (!Town || Place < 0 || Place >= static_cast<int32>(Town->places().size())) { return; }
	Town->igniteBuilding(Place, bByPlayer && Town->playerIsPlaced() ? Town->player() : hz::None);
	++Changes;
}

bool UHorizonTownSubsystem::IsByWater(const FVector& Feet) const
{
	const hz::Town* Town = GetTown();
	for (int32 I = 0; I < 9; ++I)
	{
		const FVector At = Feet + (I < 8 ? FRotator(0, I * 45, 0).Vector() * 220.0 : FVector::ZeroVector);
		if (Town && GetDistanceToTown(At) < 0.f)
		{
			const FVector In = ToLocal(At) / (hz::kTile * 100.0);
			const int32 X = FMath::FloorToInt32(In.X), Y = FMath::FloorToInt32(In.Y);
			if (X >= 0 && Y >= 0 && X < Town->map().w && Y < Town->map().h && Town->map().at(X, Y) == hz::Tile::Water) { return true; }
		}
		else if (GetWaterHeight(At) > GetLandHeight(At) + 5.f && FMath::Abs(GetWaterHeight(At) - Feet.Z) < 200.f) { return true; }
	}
	return false;
}

void UHorizonTownSubsystem::SkipDays(int32 Days) { if (Region && Days > 0) { Region->advance(Days * hz::kDay); Survey(); SettleGround(); } }
void UHorizonTownSubsystem::SkipToHour(float Hour)
{
	if (!Region) { return; }
	Region->sync();
	const int32 Minutes = hz::minutesUntil(static_cast<int>(Region->now() % hz::kDay), FMath::RoundToInt32(Hour * 60.f) % hz::kDay);
	Region->advance(Minutes);
	Survey();
	WeatherGround(static_cast<float>(Minutes) / 60.f);
}

int32 UHorizonTownSubsystem::GetResidentCount() const { const hz::Town* Town = GetTown(); return Town ? static_cast<int32>(Town->people().size()) : 0; }

FHorizonResident UHorizonTownSubsystem::GetResident(int32 Id) const
{
	FHorizonResident Out;
	const hz::Town* Town = GetTown();
	if (!Town || !IsPerson(*Town, Id)) { return Out; }
	const hz::Person& P = Town->people()[static_cast<size_t>(Id)];
	const hz::PersonView V = Town->view(Id, static_cast<double>(Town->now()) + Fraction);
	Out.Id = Id;
	Out.Name = ToF(Town->fullName(Id));
	Out.Age = Town->age(P);
	Out.Job = ToF(Town->jobTitle(P));
	Out.Doing = ToF(Town->activityText(P));
	if (IsForgetting(Id) && P.act.kind != hz::Act::Sleep) { Out.Doing += TEXT(", and looking for something they cannot name"); }
	Out.Reason = ToF(Town->reasonText(P));
	Out.Personality = ToF(Town->personality(P));
	Out.Mood = P.mood;
	Out.Location = GetTownOrigin(Here) + ToUnreal(V);
	// At a festival they are not quite where the simulation has them.
	const TArray<FHorizonStanding>& Everyone = GetStanding();
	const int32 Row = Algo::BinarySearchBy(Everyone, Id, &FHorizonStanding::Id);
	if (Row != INDEX_NONE) { Out.Location = Everyone[Row].Location; }
	Out.bWalking = V.walking;
	Out.bAsleep = !V.walking && P.act.kind == hz::Act::Sleep;
	return Out;
}

void UHorizonTownSubsystem::GetResidentLocations(TArray<int32>& OutIds, TArray<FVector>& OutLocations, int32 Index) const
{
	OutIds.Reset();
	OutLocations.Reset();
	for (const FHorizonStanding& S : GetStanding(Index))
	{
		OutIds.Add(S.Id);
		OutLocations.Add(S.Location);
	}
}

int32 UHorizonTownSubsystem::GetCourt(int32 Index) const
{
	const hz::Town* Town = GetTown(Index < 0 ? Here : Index);
	if (!Town) { return -1; }
	for (const hz::Gathering& G : Town->gatherings()) { if (G.kind == hz::GatherKind::Trial && Town->now() >= G.start && Town->now() <= G.end) { return G.place; } }
	return -1;
}

void UHorizonTownSubsystem::Listen()
{
	const hz::Town* Town = Local();
	if (!Town || Town->player() < 0 || GetCourt() < 0 || Region->playerTown() != Here || Region->playerOutside() || IsInside() || Town->people()[static_cast<size_t>(Town->player())].act.place != GetCourt()) { return; }
	for (const hz::Gathering& G : Town->gatherings())
	{
		const hz::Case* Case = G.kind == hz::GatherKind::Trial && Town->now() >= G.start && Town->now() <= G.end ? Region->justice().find(G.ref) : nullptr;
		if (!Case) { continue; }
		int32& Told = Heard.FindOrAdd(G.ref);
		if (Told < 2 && Case->stage == hz::CaseStage::Closed && !Case->account.empty()) { Told = 2; Notice = ToF(Case->account); return; }
		if (Told < 1 && Case->stage == hz::CaseStage::Charged) { Told = 1; Notice = ToF(Region->caseText(G.ref)); return; }
	}
}

int32 UHorizonTownSubsystem::GetDaysToFestival() const { return Region ? FMath::Max(0, Region->festivalDays()) : 0; }

bool UHorizonTownSubsystem::GetFeast(hz::feast::Ground& Out, int32 Index) const
{
	const hz::Town* Town = GetTown(Index < 0 ? Here : Index);
	if (!Town) { return false; }
	for (const hz::Gathering& G : Town->gatherings())
	{
		if (G.kind != hz::GatherKind::Festival || G.place < 0 || Town->now() / hz::kDay != G.start / hz::kDay) { continue; }
		const hz::Place& Pl = Town->places()[static_cast<size_t>(G.place)];
		if (!Pl.outdoor) { continue; }  // in the winter it is in the temple
		Out.x = (Pl.tx + Pl.tw / 2.f) * hz::kTile;
		Out.y = (Pl.ty + Pl.th / 2.f) * hz::kTile;
		Out.w = Pl.tw * hz::kTile;
		Out.h = Pl.th * hz::kTile;
		Out.season = static_cast<int>(hz::dateOf(G.start).season);
		Out.seed = static_cast<uint32_t>(Index < 0 ? Here : Index) * 31u + static_cast<uint32_t>(G.start / hz::kDay);
		return true;
	}
	return false;
}

const TArray<FHorizonStanding>& UHorizonTownSubsystem::GetStanding(int32 Index) const
{
	const int32 Which = Index < 0 ? Here : Index;
	TUniquePtr<FGlance>& Kept = Glances.FindOrAdd(Which);
	if (!Kept) { Kept = MakeUnique<FGlance>(); }
	const hz::Town* Town = GetTown(Which);
	if (!Town) { Kept->People.Reset(); return Kept->People; }
	const double Now = static_cast<double>(Town->now()) + Fraction;
	if (Kept->When == Now && Kept->Changes == Changes) { return Kept->People; }
	const double Seconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const bool bJumped = FMath::Abs(Now - Kept->When) > 3.0;
	const double Steps = bJumped ? 1e9 : FMath::Clamp(Seconds - Kept->Seconds, 0.0, 1.0) * 190.0;
	Kept->Seconds = Seconds;
	Kept->When = Now;
	Kept->Changes = Changes;
	Kept->People.Reset();
	const FVector Origin = GetTownOrigin(Which);
	hz::feast::Ground Square;
	const bool bFeast = GetFeast(Square, Which);
	if (!bFeast) { Kept->Places.Reset(); Kept->Room.clear(); }
	else if (Kept->Room.empty()) { Kept->Room = hz::feast::spots(Square); }
	// Everybody who came to court, by the case they came for.
	struct FHearing { const hz::Gathering* Of; const hz::Case* About; int32 Count[6] = {}; };
	TArray<FHearing> Hearings;
	for (const hz::Gathering& G : Town->gatherings())
	{
		const hz::Case* About = G.kind == hz::GatherKind::Trial && Town->now() >= G.start && Town->now() <= G.end ? Region->justice().find(G.ref) : nullptr;
		if (About && Hearings.Num() < 2 && (Hearings.IsEmpty() || Hearings[0].Of->place == G.place)) { Hearings.Add({ &G, About }); }
	}
	if (Hearings.IsEmpty()) { Kept->Session = -1; }
	else if (const int64 Session = Hearings[0].Of->start * 4 + Hearings.Num(); Session != Kept->Session)
	{
		Kept->Session = Session;
		Kept->Benches.Reset();
		Kept->Court = hz::court::room(Town->places()[static_cast<size_t>(Hearings[0].Of->place)], Hearings.Num());
	}
	TSet<int32> Taken;
	for (const TPair<int32, int32>& Each : Kept->Places) { Taken.Add(Each.Value); }
	int32 Free = 0;
	for (const hz::Person& P : Town->people())
	{
		if (!P.alive || !P.inTown || P.player) { continue; }
		const hz::PersonView V = Town->view(P.id, Now);
		FHorizonStanding Stands{ P.id, Origin + ToUnreal(V), V.walking };
		// The simulation only knows that they are in the square. Who dances, who eats and who looks on is settled here.
		FVector Aside = FVector::ZeroVector;
		FVector* Was = Kept->Aside.Find(P.id);
		const bool bThere = bFeast && P.act.kind == hz::Act::Attend && !V.walking && !V.indoors && FMath::Abs(V.pos.x - Square.x) <= Square.w / 2 + 1 && FMath::Abs(V.pos.y - Square.y) <= Square.h / 2 + 1;
		if (bThere)
		{
			int32* Place = Kept->Places.Find(P.id);
			if (!Place)
			{
				while (Taken.Contains(Free)) { ++Free; }
				Taken.Add(Free);
				Place = &Kept->Places.Add(P.id, Free);
			}
			const hz::feast::Guest Guest = hz::feast::guest(Square, Kept->Room, *Place, static_cast<float>(FMath::Fmod(Seconds, 36000.0)));
			Aside = Origin + FVector(Guest.at.x, Guest.at.y, Guest.at.z) * 100.0 - Stands.Location;
			Stands.Feasting = static_cast<int32>(Guest.part);
			Stands.Yaw = FMath::RadiansToDegrees(Guest.yaw);
		}
		else if (!V.walking) { Kept->Places.Remove(P.id); }
		const hz::court::Room& Court = Kept->Court;
		const bool bHall = !Hearings.IsEmpty() && Court.good && V.indoors && V.floor == 0 && V.pos.x >= Court.x && V.pos.y >= Court.y && V.pos.x <= Court.x + Court.w && V.pos.y <= Court.y + Court.h;
		const bool bTried = bHall && !V.walking && P.act.kind == hz::Act::Attend && P.act.place == Hearings[0].Of->place;
		if (bTried)
		{
			int32 Of = 0;
			hz::court::Part Part = hz::court::Part::Watch;
			for (int32 I = 0; I < Hearings.Num() && Part == hz::court::Part::Watch; ++I) { Part = hz::court::part(*Town, *Hearings[I].About, P.id); if (Part != hz::court::Part::Watch) { Of = I; } }
			int32 Number = 0;
			if (Part == hz::court::Part::Watch)
			{
				// They keep the place that they found.
				const int32* Bench = Kept->Benches.Find(P.id);
				Number = Bench ? *Bench : Kept->Benches.Add(P.id, Kept->Benches.Num());
				Of = Number % Hearings.Num();
			}
			else
			{
				// Two hearings share the watch between them.
				if (Part == hz::court::Part::Guard && Hearings.Num() > 1 && Hearings[1].Count[2] < Hearings[0].Count[2]) { Of = 1; }
				Number = Hearings[Of].Count[static_cast<int32>(Part)]++;
			}
			const double Minutes = static_cast<double>(Town->now() % hz::kDay) + Fraction - 10 * 60;
			const hz::court::Guest Guest = hz::court::guest(Court, Part, Number, Of, Hearings.Num(), static_cast<float>(Minutes), static_cast<float>(hz::kVerdictAt - 10 * 60));
			Aside = Origin + FVector(Guest.at.x, Guest.at.y, Guest.at.z) * 100.0 - Stands.Location;
			Stands.Trying = static_cast<int32>(Guest.way);
			Stands.Yaw = FMath::RadiansToDegrees(Guest.yaw);
		}
		if (bThere || bTried || Was)
		{
			// They walk over to it, and back.
			const FVector Before = Was ? *Was : FVector::ZeroVector, After = V.indoors && !bHall ? Aside : FMath::VInterpConstantTo(Before, Aside, 1.f, static_cast<float>(Steps));
			if (!After.Equals(Aside, 40.0)) { Stands.bWalking = true; Stands.Feasting = Stands.Trying = -1; }
			Stands.Location += After;
			if (!bThere && !bTried && After.IsNearlyZero(1.0)) { Kept->Aside.Remove(P.id); } else { Kept->Aside.Add(P.id, After); }
		}
		Kept->People.Add(Stands);
	}
	return Kept->People;
}

FString UHorizonTownSubsystem::Talk(int32 Id, EHorizonTopic Topic, int32 About)
{
	hz::Town* Town = Local();
	if (!Town || Region->playerTown() != Here || Region->playerOutside() || !IsPerson(*Town, Id)) { return FString(); }
	++Changes;
	const FString Said = ToF(Town->talk(Id, static_cast<hz::Topic>(Topic), About));
	Region->sync();  // everywhere else has to live through the same minutes
	return Said;
}

bool UHorizonTownSubsystem::FindBeasts(int32 Kind, const FVector& Near, FVector& Out) const
{
	if (!Region) { return false; }
	double Least = TNumericLimits<double>::Max();
	for (const hz::Band& B : Region->wilds().bands)
	{
		if (static_cast<int32>(B.kind) != Kind || B.count < 1) { continue; }
		const hz::Vec2 At = Country->place(Region->where(B, GetMinutes()));
		const FVector Spot(At.x * 100.0, At.y * 100.0, 0);
		const double Away = FVector::DistSquared2D(Spot, Near);
		if (Away < Least && GetDistanceToTown(Spot) > 6000.f && (GetWaterHeight(Spot) < GetLandHeight(Spot)) != (B.kind == hz::Beast::Serpent)) { Least = Away; Out = Spot; }
	}
	Out.Z = FMath::Max(GetLandHeight(Out), GetWaterHeight(Out));
	return Least < TNumericLimits<double>::Max();
}

FString UHorizonTownSubsystem::GetThreat() const { return !Region ? FString() : ToF(IsInside() ? Region->deepFacing() : Region->facingText()); }

bool UHorizonTownSubsystem::IsInside() const { return Region && Region->depths().inside >= 0; }
int32 UHorizonTownSubsystem::GetTorchlight() const { return Region ? Region->depths().light : 0; }

FVector UHorizonTownSubsystem::GetHallOrigin() const
{
	if (!IsInside() || !Country) { return FVector::ZeroVector; }
	const hz::Country::Landmark& L = Country->landmarks[static_cast<size_t>(Region->depths().inside)];
	return FVector(L.x - 32.f, L.y, L.z + 1500.f) * 100.0;
}

float UHorizonTownSubsystem::GetShelter(const FVector& Eye) const
{
	if (!IsInside() || !Halls) { return 0.f; }
	const FVector Spot = (Eye - GetHallOrigin()) / 100.0;
	const int32 In = Halls->hallAt({ static_cast<float>(Spot.X), static_cast<float>(Spot.Y), static_cast<float>(Spot.Z) });
	return Halls->halls[static_cast<size_t>(In >= 0 ? In : Region->depths().at)].sky ? 0.f : 1.f;
}

bool UHorizonTownSubsystem::GetHall(int32 Index, FVector& OutFeet, FVector2D& OutSize) const
{
	if (!IsInside() || !Halls || Index < 0 || Index >= static_cast<int32>(Halls->halls.size())) { return false; }
	const hz::depths::Chamber& C = Halls->halls[static_cast<size_t>(Index)];
	OutFeet = GetHallOrigin() + FVector(C.x + C.w / 2, C.y + C.h / 2, C.floor) * 100.0;
	OutSize = FVector2D(C.w, C.h) * 100.0;
	return true;
}

void UHorizonTownSubsystem::Attend(bool bMove)
{
	const hz::Depths& W = Region->depths();
	auto Stand = [this](const hz::figure::V3& At) { return GetHallOrigin() + FVector(At.x, At.y, At.z) * 100.0; };
	if (W.inside != Inside)
	{
		const int32 Was = Inside;
		Inside = W.inside;
		Hall = Inside >= 0 ? W.at : -1;
		Halls.Reset();
		if (Inside >= 0)
		{
			Halls = MakeUnique<hz::depths::Plan>(hz::depths::plan(W.delves[static_cast<size_t>(Inside)]));
			if (bMove) { Move = Stand(Halls->door); }
		}
		else if (bMove)
		{
			// Back where they went in, or beside the place if nobody knows where that was.
			const hz::Country::Landmark& L = Country->landmarks[static_cast<size_t>(Was)];
			FVector Feet = Doorstep ? *Doorstep : FVector(L.x + L.flat + 3.f, L.y, 0.f) * 100.0;
			if (!Region->playerOutside()) { FRotator Unused; GetStart(Feet, Unused); }
			else { Feet.Z = GetLandHeight(Feet); }
			Move = Feet;
		}
		return;
	}
	if (Inside < 0 || W.at == Hall) { return; }
	Hall = W.at;
	if (bMove && Halls) { Move = Stand(Halls->halls[static_cast<size_t>(Hall)].middle()); }
}

TOptional<FVector> UHorizonTownSubsystem::GetFoothold(int32 Place) const
{
	const hz::Town* Town = GetTown();
	if (!Town || Place < 0 || Place >= static_cast<int32>(Town->places().size())) { return {}; }
	const hz::Place& Pl = Town->places()[static_cast<size_t>(Place)];
	const FVector Corner = GetTownOrigin(Here);
	if (!Pl.outdoor && Pl.built)
	{
		const FVector Inward = Pl.facing == 0 ? FVector(0, -1, 0) : Pl.facing == 1 ? FVector(1, 0, 0) : Pl.facing == 2 ? FVector(0, 1, 0) : FVector(-1, 0, 0);
		for (const hz::Door& D : Pl.doors) { if (D.b == -1) { return Corner + FVector(D.x * 100.0, D.y * 100.0, 0) + Inward * 110.0; } }
	}
	if (!Pl.outdoor) { return {}; }  // a plot with nothing on it yet, where they are standing already
	return Corner + FVector((Pl.tx + Pl.tw / 2.0) * hz::kTile * 100.0, (Pl.ty + Pl.th / 2.0) * hz::kTile * 100.0, -StreetDrop);
}

bool UHorizonTownSubsystem::TakeMove(FVector& OutFeet)
{
	if (!Move) { return false; }
	OutFeet = *Move;
	Move.Reset();
	return true;
}

FVector UHorizonTownSubsystem::KeepInHall(const FVector& Feet) const
{
	if (!IsInside() || !Halls) { return Feet; }
	const hz::Depths& W = Region->depths();
	const hz::depths::Chamber& C = Halls->halls[static_cast<size_t>(W.at)];
	const FVector Origin = GetHallOrigin(), Spot = (Feet - Origin) / 100.0;
	// Whoever fights with their own hands may also run on their own feet.
	const bool bFacing = !bByHand && (W.haunt >= 0 || W.band >= 0);
	// On the steps to another level, and not fallen through the floor.
	const int32 In = Halls->hallAt({ static_cast<float>(Spot.X), static_cast<float>(Spot.Y), static_cast<float>(Spot.Z) });
	if (!bFacing && In >= 0 && Spot.Z > Halls->halls[static_cast<size_t>(In)].floor - 0.3) { return Feet; }
	if (Spot.Z < C.floor - 0.8)
	{
		const hz::figure::V3 M = C.middle();
		return Origin + FVector(M.x, M.y, M.z) * 100.0;
	}
	if (!bFacing) { return Feet; }
	return Origin + FVector(FMath::Clamp(Spot.X, C.x + 0.35, C.x + C.w - 0.35), FMath::Clamp(Spot.Y, C.y + 0.35, C.y + C.h - 0.35), Spot.Z) * 100.0;
}

FString UHorizonTownSubsystem::Reach(const FVector& Eye, const FVector& Direction, TFunction<hz::DeedResult()>* Act) const
{
	if (!IsInside() || !Halls) { return FString(); }
	const hz::Depths& W = Region->depths();
	if (W.haunt >= 0 || W.band >= 0) { return FString(); }
	const hz::Delve& D = W.delves[static_cast<size_t>(W.inside)];
	const FVector Origin = GetHallOrigin();
	hz::Region* R = Region.Get();
	FString Best;
	double Least = 1e9;
	// The nearest of whatever is close by and roughly ahead.
	auto Offer = [&](const hz::figure::V3& At, double Up, double Near, const FString& Label, TFunction<hz::DeedResult()> Do)
	{
		const FVector To = Origin + FVector(At.x, At.y, At.z + Up) * 100.0 - Eye;
		const double Far = To.Size(), Flat = To.Size2D();
		if (Flat > Near || FMath::Abs(To.Z) > 220.0 || Far >= Least) { return; }
		if (Flat > 60.0 && (FVector(To.X, To.Y, 0).GetSafeNormal() | FVector(Direction.X, Direction.Y, 0).GetSafeNormal()) < 0.7) { return; }
		Least = Far;
		Best = Label;
		if (Act) { *Act = MoveTemp(Do); }
	};
	for (size_t I = 0; I < D.relics.size(); ++I)
	{
		const hz::Relic& Q = D.relics[I];
		if (Q.hall != W.at || Q.hidden || Q.held != hz::Held::There) { continue; }
		const int Id = hz::relicId(W.inside, static_cast<int>(I));
		const hz::figure::V3 At = hz::depths::relicSpot(*Halls, D, static_cast<int>(I));
		if (Q.kind == hz::RelicKind::Stone) { Offer(At, 1.0, 190.0, TEXT("read the words in the stone"), [R, Id] { return R->readRelic(Id); }); }
		else { Offer(At, 0.2, 170.0, TEXT("take ") + ToF(R->relicName(Id)), [R, Id] { return R->take(Id); }); }
	}
	for (size_t I = 0; I < D.gaps.size(); ++I)
	{
		const hz::Gap& G = D.gaps[I];
		if (!G.shut || G.kind == hz::GapKind::Hidden || (G.a != W.at && G.b != W.at)) { continue; }
		const hz::figure::V3 A = Halls->halls[static_cast<size_t>(G.a)].middle(), B = Halls->halls[static_cast<size_t>(G.b)].middle();
		const hz::depths::Chamber& C = Halls->halls[static_cast<size_t>(W.at)];
		// Somewhere on the wall of this hall, on the way to the other.
		const hz::figure::V3 Mid = (A + B) * 0.5f;
		const hz::figure::V3 At{ FMath::Clamp(Mid.x, C.x, C.x + C.w), FMath::Clamp(Mid.y, C.y, C.y + C.h), C.floor };
		const int Gap = static_cast<int>(I);
		Offer(At, 1.3, 260.0, G.kind == hz::GapKind::Rubble ? TEXT("clear the stones away") : TEXT("open the door"), [R, Gap] { return R->force(Gap); });
	}
	for (const hz::depths::Steps& S : Halls->steps)
	{
		if (S.upper == W.at) { Offer(S.top, 0.5, 175.0, TEXT("go down the steps"), nullptr); }
		else if (S.lower == W.at) { Offer(S.foot, 1.0, 175.0, TEXT("climb the steps"), nullptr); }
	}
	if (W.at == 0)
	{
		hz::figure::V3 Out = Halls->door;
		Out.y -= 0.9f;
		Offer(Out, 1.3, 190.0, TEXT("go back outside"), [R] { return R->leaveDeep(); });
	}
	return Best;
}

bool UHorizonTownSubsystem::GetPost(const FVector& Feet, FHorizonPost& Out) const
{
	Out = FHorizonPost();
	const hz::Town* Town = GetTown();
	if (!Town || Town->player() < 0 || Region->playerTown() != Here || Region->playerOutside() || IsInside()) { return false; }
	const hz::Person& Me = Town->people()[static_cast<size_t>(Town->player())];
	if (Me.business < 0) { return false; }
	const hz::Business& Shop = Town->businesses()[static_cast<size_t>(Me.business)];
	const FVector At = (Feet - GetTownOrigin(Here)) / 100.0;
	for (const hz::Id Each : { Shop.workplace, Shop.place })
	{
		if (Each < 0) { continue; }
		const hz::Place& Pl = Town->places()[static_cast<size_t>(Each)];
		const double Rim = Pl.outdoor ? 6.0 : Shop.kind == hz::BizKind::Farm ? 10.0 : 1.5;
		if (At.X < Pl.tx * hz::kTile - Rim || At.Y < Pl.ty * hz::kTile - Rim || At.X > (Pl.tx + Pl.tw) * hz::kTile + Rim || At.Y > (Pl.ty + Pl.th) * hz::kTile + Rim) { continue; }
		Out.Place = Shop.workplace >= 0 ? Shop.workplace : Shop.place;
		Out.Trade = static_cast<int32>(Shop.kind);
		Out.Skill = Me.skill[static_cast<size_t>(Shop.kind)];
		Out.Refusal = ToF(Town->workRefusal());
		return Out.Refusal.IsEmpty();
	}
	return false;
}

FString UHorizonTownSubsystem::WorkByHand(int32 Minutes, float Care)
{
	hz::Town* Town = Local();
	if (!Town || Town->player() < 0) { return FString(); }
	++Changes;
	// They may be standing in the yard, or between two rows, which the simulation calls somewhere else.
	const hz::Id Shop = Town->people()[static_cast<size_t>(Town->player())].business;
	if (Shop >= 0)
	{
		const hz::Business& At = Town->businesses()[static_cast<size_t>(Shop)];
		Town->placePlayer(At.workplace >= 0 ? At.workplace : At.place);
	}
	const FString Said = ToF(Town->workByHand(Minutes, Care).text);
	Region->sync();
	Survey();
	WeatherGround(static_cast<float>(Minutes) / 60.f);
	return Said;
}

bool UHorizonTownSubsystem::GetSpire(FTransform& Out) const
{
	const int32 Mark = Region && Country ? Region->spireMark() : -1;
	if (Mark < 0 || Mark >= static_cast<int32>(Country->landmarks.size())) { return false; }
	const hz::Country::Landmark& L = Country->landmarks[static_cast<size_t>(Mark)];
	Out = FTransform(FRotator(0, FMath::RadiansToDegrees(L.turn), 0), FVector(L.x, L.y, L.z) * 100.0, FVector(L.size * 100.0));
	return true;
}

float UHorizonTownSubsystem::GetBreath() const
{
	const float T = static_cast<float>((GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) - Breath);
	return T < 0.f || T > 2.6f ? 0.f : T < 0.3f ? T / 0.3f : FMath::Square(1.f - (T - 0.3f) / 2.3f);
}

bool UHorizonTownSubsystem::IsForgetting(int32 Id) const
{
	if (!Region || Region->vigil().lit() || Region->playerTown() != Here) { return false; }
	if (const int64 Now = Region->now() / 10; Now != ForgettingAt)
	{
		ForgettingAt = Now;
		Forgetting.Reset();
		for (const hz::Id Who : Region->spireLost()) { Forgetting.Add(Who); }
	}
	return Forgetting.Contains(Id);
}

UHorizonTownSubsystem::ESpire UHorizonTownSubsystem::AtSpire(const FVector& Eye, const FVector& Direction) const
{
	FTransform Stands;
	if (IsInside() || !GetSpire(Stands) || FVector::DistSquared2D(Eye, Stands.GetLocation()) > FMath::Square(3000.0)) { return ESpire::Nothing; }
	const FVector At = Stands.InverseTransformPosition(Eye), Ahead = Stands.InverseTransformVectorNoScale(Direction).GetSafeNormal();
	auto Faces = [&](const FVector& What) { return (((What - At) * FVector(1, 1, 0)).GetSafeNormal() | (Ahead * FVector(1, 1, 0)).GetSafeNormal()) > 0.6; };
	if (const double Up = At.Z - hz::plants::SpireFloor; Up > 0.2 && Up < 3.5)
	{
		if (const FVector Head(hz::plants::SpireStair, 0, At.Z); FVector::Dist(At, Head) < 1.9 && (FVector::Dist(At, Head) < 0.6 || Faces(Head))) { return ESpire::Down; }
		if (!Region->vigil().lit() && At.Size2D() < 2.2 && (At.Size2D() < 0.5 || Faces(FVector::ZeroVector))) { return ESpire::Hollow; }
		return ESpire::Nothing;
	}
	return At.Z < 6.0 && FVector::Dist2D(At, FVector(hz::plants::SpireDoor - 0.8, 0, 0)) < 3.2 && Faces(FVector::ZeroVector) ? ESpire::Up : ESpire::Nothing;
}

TArray<FHorizonLeft> UHorizonTownSubsystem::GetLeft() const
{
	TArray<FHorizonLeft> Out;
	const hz::Town* Town = GetTown();
	if (!Town || IsInside()) { return Out; }
	const FVector Corner = GetTownOrigin(Here);
	for (const hz::Case& Of : Region->justice().list)
	{
		if (Of.town != Here || Of.clues.empty() || !Region->fresh(Of)) { continue; }
		const std::vector<hz::clue::Spot> Spots = hz::clue::spots(Town->places()[static_cast<size_t>(Of.place)], Of, -StreetDrop / 100.f);
		for (size_t I = 0; I < Of.clues.size(); ++I)
		{
			const hz::Clue& C = Of.clues[I];
			const hz::figure::V3& At = Spots[I].at;
			Out.Add({ Of.id, static_cast<int32>(I), static_cast<int32>(C.kind), C.value, C.found, Corner + FVector(At.x, At.y, At.z) * 100.0, FMath::RadiansToDegrees(Spots[I].yaw) });
		}
	}
	return Out;
}

TOptional<FHorizonLeft> UHorizonTownSubsystem::Notices(const FVector& Eye, const FVector& Direction) const
{
	TOptional<FHorizonLeft> Best;
	if (!Region || IsInside() || Region->playerTown() != Here || Region->playerOutside()) { return Best; }
	double Most = 0.9;
	for (const FHorizonLeft& L : GetLeft())
	{
		const FVector To = L.At + FVector(0, 0, 4) - Eye;
		if (L.bFound || To.Size() > 260.0) { continue; }
		// Soap can't be seen. Whoever stands over it smells it, if nothing better is in front of them.
		const bool bSmell = L.Kind == static_cast<int32>(hz::ClueKind::Habit) && L.Value == 6;
		const double Ahead = bSmell ? (To.Size2D() < 110.0 ? 0.901 : 0.0) : To.GetSafeNormal() | Direction;
		if (Ahead <= Most || GetWorld()->LineTraceTestByChannel(Eye, L.At + FVector(0, 0, 4) - To.GetSafeNormal() * 6.0, ECC_Visibility)) { continue; }
		Most = Ahead;
		Best = L;
	}
	return Best;
}

void UHorizonTownSubsystem::Track(int32 Band)
{
	Followed.Reset();
	const hz::Band* Found = Region ? Region->wilds().find(Band) : nullptr;
	if (!Found || !Country || !Doorstep) { return; }
	Followed = MakeUnique<FFollowed>();
	Followed->Last = Country->place(Region->where(*Found, GetMinutes()));
	Followed->Trail.begin(*Country, Band, Found->kind, { static_cast<float>(Doorstep->X / 100.0), static_cast<float>(Doorstep->Y / 100.0) }, Followed->Last);
}

void UHorizonTownSubsystem::FollowOn()
{
	if (!Followed || !Doorstep || !Region || IsInside()) { return; }
	const hz::Vec2 Feet{ static_cast<float>(Doorstep->X / 100.0), static_cast<float>(Doorstep->Y / 100.0) };
	const hz::Band* Found = Region->wilds().find(Followed->Trail.band);
	if (!Found)
	{
		// Whoever was there when it ended needs no telling.
		const bool bSaw = FMath::Square(Feet.x - Followed->Last.x) + FMath::Square(Feet.y - Followed->Last.y) < FMath::Square(150.f);
		if (!bSaw && Notice.IsEmpty()) { Notice = TEXT("The trail has gone cold. Whatever you were following, somebody or something else got there first."); }
		Followed.Reset();
		return;
	}
	Followed->Last = Country->place(Region->where(*Found, GetMinutes()));
	Followed->Trail.follow(*Country, Feet, Followed->Last);
}

TArray<FTransform> UHorizonTownSubsystem::GetTracks(const FVector& Near, double Within, int32& OutKind) const
{
	TArray<FTransform> Out;
	OutKind = -1;
	if (!Followed || IsInside()) { return Out; }
	OutKind = static_cast<int32>(Followed->Trail.kind);
	for (const hz::trail::Mark& M : Followed->Trail.marks)
	{
		FVector At(M.x * 100.0, M.y * 100.0, 0);
		if (M.wet || FVector::DistSquared2D(At, Near) > FMath::Square(Within)) { continue; }
		// Flat on whatever slope there is.
		const FVector Ahead(FMath::Cos(M.yaw), FMath::Sin(M.yaw), 0), Aside(-Ahead.Y, Ahead.X, 0);
		At.Z = GetLandHeight(At);
		const FVector Rise = Ahead * 120.0 + FVector(0, 0, GetLandHeight(At + Ahead * 60.0) - GetLandHeight(At - Ahead * 60.0));
		const FVector Lean = Aside * 80.0 + FVector(0, 0, GetLandHeight(At + Aside * 40.0) - GetLandHeight(At - Aside * 40.0));
		Out.Add(FTransform(FRotationMatrix::MakeFromXY(Rise, Lean).ToQuat(), At + FVector(0, 0, 2), FVector(100.0)));
	}
	return Out;
}

FString UHorizonTownSubsystem::GetTrailText() const
{
	const hz::Band* Found = Followed && Doorstep && Region && !IsInside() ? Region->wilds().find(Followed->Trail.band) : nullptr;
	return Found ? ToF(Followed->Trail.read({ static_cast<float>(Doorstep->X / 100.0), static_cast<float>(Doorstep->Y / 100.0) }, Followed->Last, Found->count)) : FString();
}

bool UHorizonTownSubsystem::GetTrailAhead(FVector& Out) const
{
	if (!Followed || Followed->Trail.marks.empty()) { return false; }
	const hz::trail::Mark& M = Followed->Trail.marks[static_cast<size_t>(FMath::Min(Followed->Trail.best + 20, static_cast<int32>(Followed->Trail.marks.size()) - 1))];
	Out = FVector(M.x * 100.0, M.y * 100.0, 0);
	Out.Z = FMath::Max(GetLandHeight(Out), GetWaterHeight(Out));
	return true;
}

FString UHorizonTownSubsystem::GetAtHand(const FVector& Eye, const FVector& Direction) const
{
	switch (AtSpire(Eye, Direction))
	{
	case ESpire::Up: return TEXT("climb the stair");
	case ESpire::Hollow: return TEXT("put your hand in the hollow");
	case ESpire::Down: return TEXT("go down");
	default: break;
	}
	if (const TOptional<FHorizonLeft> L = Notices(Eye, Direction)) { return UTF8_TO_TCHAR(hz::clue::ask({ static_cast<hz::ClueKind>(L->Kind), static_cast<uint8_t>(L->Value) })); }
	return Reach(Eye, Direction, nullptr);
}

FString UHorizonTownSubsystem::UseAtHand(const FVector& Eye, const FVector& Direction)
{
	if (const ESpire What = AtSpire(Eye, Direction); What != ESpire::Nothing)
	{
		FTransform Stands;
		GetSpire(Stands);
		if (What == ESpire::Hollow)
		{
			++Changes;
			const bool bFirst = !Region->vigil().climbed;
			const hz::DeedResult Done = Region->climbSpire();
			if (Done.ok && bFirst) { Breath = GetWorld()->GetTimeSeconds(); }
			Region->sync();
			Survey();
			return ToF(Done.text);
		}
		if (What == ESpire::Up) { Move = Stands.TransformPosition(FVector(hz::plants::SpireArrives, 0, hz::plants::SpireFloor + 0.05)); return TEXT("You count nine steps, and there is a tenth. You climb until your legs shake."); }
		FVector Feet = Stands.TransformPosition(FVector(hz::plants::SpireDoor + 0.6, 0, 0));
		Feet.Z = GetLandHeight(Feet);
		Move = Feet;
		return TEXT("You go down with one hand on the wall.");
	}
	if (const TOptional<FHorizonLeft> L = Notices(Eye, Direction))
	{
		++Changes;
		FString Told = ToF(Region->pickOut(L->Case, L->Index).text);
		Region->sync();
		Survey();
		int32 Rest = 0;
		if (const hz::Case* Of = Region->justice().find(L->Case)) { for (const hz::Clue& C : Of->clues) { Rest += !C.found; } }
		return Told + (Rest > 0 ? TEXT(" There is more here than this.") : TEXT(" That is all there is to find. Now somebody has to be asked where they were."));
	}
	TFunction<hz::DeedResult()> Act;
	if (Reach(Eye, Direction, &Act).IsEmpty() || !Act) { return FString(); }
	++Changes;
	const FString Told = ToF(Act().text);
	Region->sync();
	Attend();
	return Told;
}

TArray<FString> UHorizonTownSubsystem::GetNamesKnown() const
{
	TArray<FString> Out;
	if (!IsInside() || Region->depths().haunt < 0) { return Out; }
	for (const int32_t Figure : Region->namesKnown()) { Out.Add(ToF(Region->history().nameOf(Figure))); }
	if (Out.Num() > 5) { Out.SetNum(5); }
	return Out;
}

FString UHorizonTownSubsystem::SayName(int32 Which)
{
	if (!IsInside() || Which < 0 || Which >= GetNamesKnown().Num()) { return FString(); }
	++Changes;
	const FString Told = ToF(Region->speakName(Region->namesKnown()[static_cast<size_t>(Which)]).text);
	Region->sync();
	Attend();
	return Told;
}

FString UHorizonTownSubsystem::FaceThreat(EHorizonStance Stance)
{
	if (IsInside())
	{
		if (Region->deepFacing().empty()) { return FString(); }
		++Changes;
		const FString Went = ToF(Region->stand(static_cast<hz::Stance>(Stance)).text);
		Region->sync();
		Attend();
		return Went;
	}
	if (!Region || Region->facingText().empty()) { return FString(); }
	++Changes;
	const FString Told = ToF(Region->face(static_cast<hz::Stance>(Stance)).text);
	Region->sync();
	return Told;
}

FString UHorizonTownSubsystem::DoDeed(EHorizonDeed Deed, int32 Target, int32 About, int32 Coins)
{
	hz::Town* Town = Local();
	if (!Town || Region->playerTown() != Here || Region->playerOutside()) { return FString(); }
	++Changes;
	const FString Told = ToF(Town->deed(static_cast<hz::Deed>(Deed), Target, About, Coins).text);
	Region->sync();
	return Told;
}

TArray<FHorizonSheet> UHorizonTownSubsystem::GetDoings(int32 Id, int32 Other, const FVector& At)
{
	TArray<FHorizonSheet> Out;
	if (Offered) { Offered->Sheets.clear(); }
	if (!Region || Region->playerTown() < 0) { return Out; }
	if (!Offered) { Offered = MakeUnique<FOffered>(); }
	if (Id < 0) { Offered->Sheets = hz::doingsHere(*Region, GetLandmark(At), Region->playerTown() == Here ? GetPlot(At) : -1, &Offered->Bench); }
	else if (Region->playerTown() == Here && !Region->playerOutside()) { Offered->Sheets = hz::doingsWith(*Region, Id, Other); }
	for (const hz::Sheet& Sheet : Offered->Sheets)
	{
		FHorizonSheet& Shown = Out.AddDefaulted_GetRef();
		Shown.Title = ToF(Sheet.title);
		Shown.Note = ToF(Sheet.note);
		Shown.bNext = !Offered->Bench.next.empty() && Sheet.title == Offered->Bench.next;
		for (const hz::Doing& Each : Sheet.list) { Shown.Labels.Add(ToF(Each.label)); Shown.Dark.Add(Each.dark); }
	}
	Offered->Bench.next.clear();
	return Out;
}

FString UHorizonTownSubsystem::DoThis(int32 Sheet, int32 Which)
{
	if (!Region || !Offered || Sheet < 0 || Which < 0 || Sheet >= static_cast<int32>(Offered->Sheets.size())) { return FString(); }
	const std::vector<hz::Doing>& List = Offered->Sheets[static_cast<size_t>(Sheet)].list;
	if (Which >= static_cast<int32>(List.size())) { return FString(); }
	const hz::Doing Deed = List[static_cast<size_t>(Which)];
	Offered->Sheets.clear();  // what is possible may be different afterwards
	++Changes;
	auto Whereabouts = [this] { const hz::Town& T = Region->town(Region->playerTown()); return Region->playerOutside() || IsInside() ? -1 : T.people()[static_cast<size_t>(T.player())].act.place; };
	const int32 Town = Region->playerTown(), Place = Whereabouts();
	// Whoever it is cast on may be elsewhere by the time it is over.
	TOptional<FVector> On;
	if (Deed.school >= 0 && Deed.on >= 0)
	{
		TArray<int32> Ids;
		TArray<FVector> Spots;
		GetResidentLocations(Ids, Spots);
		if (const int32 Found = Ids.Find(Deed.on); Found != INDEX_NONE) { On = Spots[Found]; }
	}
	const float Strain = Region->magic().strain;
	const hz::DeedResult Done = Deed.act();
	const FString Told = ToF(Done.text);
	if (Deed.quarry >= 0 && Done.ok) { Track(Deed.quarry); }
	if (Deed.school >= 0 && (Done.ok || Region->magic().strain > Strain)) { Spell = { Spell.Serial + 1, Deed.school, Deed.other, Done.ok, On }; }
	Region->sync();
	Survey();
	Attend();
	// A deed can take the player somewhere else: to the watch house, a cell, or home to bed.
	if (const int32 Now = Whereabouts(); !Move && Now >= 0 && (Now != Place || Region->playerTown() != Town)) { Here = Region->playerTown(); Move = GetFoothold(Now); }
	PlayerPlace = -1;
	return Told;
}

float UHorizonTownSubsystem::Struck(float Hit) { return Region ? Region->struck(Hit) : 0.f; }

FVector UHorizonTownSubsystem::GetBandSpot(int32 Band) const
{
	const hz::Band* Found = Region ? Region->wilds().find(Band) : nullptr;
	if (!Found) { return FVector::ZeroVector; }
	const hz::Vec2 At = Country->place(Region->where(*Found, GetMinutes()));
	FVector Spot(At.x * 100.0, At.y * 100.0, 0);
	Spot.Z = FMath::Max(GetLandHeight(Spot), GetWaterHeight(Spot));
	return Spot;
}

bool UHorizonTownSubsystem::Rouse(int32 Band) { return Region && Region->rouse(Band); }
float UHorizonTownSubsystem::GetForce() const { return Region ? Region->force() : 1.f; }

float UHorizonTownSubsystem::Mauled(float Hit, FString& OutTold)
{
	if (!Region) { return 0.f; }
	std::string Told;
	const float Hurt = Region->mauled(Hit, Told);
	OutTold = ToF(Told).TrimStart();
	return Hurt;
}

FString UHorizonTownSubsystem::ThrowFood(bool& bOutTaken)
{
	bOutTaken = false;
	if (!Region) { return FString(); }
	const hz::DeedResult Told = Region->throwFood();
	bOutTaken = Told.ok;
	return ToF(Told.text);
}

FString UHorizonTownSubsystem::Faced(int32 Band, int32 Felled, bool bDown)
{
	if (!Region) { return FString(); }
	++Changes;
	const FString Told = ToF(Region->faced(Band, Felled, bDown).text);
	Region->sync();
	return Told;
}

float UHorizonTownSubsystem::DeepMauled(float Hit, FString& OutTold)
{
	if (!Region) { return 0.f; }
	std::string Told;
	const float Hurt = Region->deepMauled(Hit, Told);
	OutTold = ToF(Told).TrimStart();
	return Hurt;
}

float UHorizonTownSubsystem::FellowStruck(int32 Id, float Hit, FString& OutTold)
{
	if (!Region) { return 0.f; }
	std::string Told;
	const float Hurt = Region->deepStruck(Id, Hit, Told);
	OutTold = ToF(Told);
	return Hurt;
}

int32 UHorizonTownSubsystem::AskAnyAlong(int32 Many)
{
	if (!Region || Region->playerTown() < 0) { return 0; }
	const int32 People = static_cast<int32>(Region->town(Region->playerTown()).people().size());
	for (int32 I = 0; I < People && GetCompanySize() < Many; ++I) { Region->askAlong(static_cast<hz::Id>(I)); }
	return GetCompanySize();
}

int32 UHorizonTownSubsystem::GetCompanySize() const { return Region ? static_cast<int32>(Region->company().size()) : 0; }
bool UHorizonTownSubsystem::IsCompanyOut() const { return Region && Region->companyOut(); }

void UHorizonTownSubsystem::FightByHand() { if (Region && !Region->byHand()) { Region->fightByHand(true); } }

float UHorizonTownSubsystem::FoesStruck(float Hit, FString& OutTold)
{
	if (!Region) { return 0.f; }
	std::string Told;
	const float Hurt = Region->foesStruck(Hit, Told);
	OutTold = ToF(Told).TrimStart();
	return Hurt;
}

FString UHorizonTownSubsystem::FoesOver(int32 Felled, int32 How)
{
	if (!Region) { return FString(); }
	++Changes;
	const FString Told = ToF(Region->foesOver(Felled, static_cast<hz::Region::Bout>(How)).text);
	Region->sync();
	return Told;
}

FString UHorizonTownSubsystem::PayFoes(bool& bOutTaken)
{
	bOutTaken = false;
	if (!Region) { return FString(); }
	++Changes;
	const hz::DeedResult Told = Region->payFoes();
	bOutTaken = Told.ok;
	return ToF(Told.text);
}

FString UHorizonTownSubsystem::DeepThrow(bool& bOutTaken)
{
	bOutTaken = false;
	if (!Region) { return FString(); }
	const hz::DeedResult Told = Region->deepThrow();
	bOutTaken = Told.ok;
	return ToF(Told.text);
}

FString UHorizonTownSubsystem::DeepFaced(int32 How)
{
	if (!Region) { return FString(); }
	++Changes;
	const FString Told = ToF(Region->deepFaced(static_cast<hz::Region::Bout>(How)).text);
	Region->sync();
	Attend();
	return Told;
}

bool UHorizonTownSubsystem::IsInHall(const FVector& Feet, float Rim) const
{
	if (!IsInside() || !Halls) { return false; }
	const hz::depths::Chamber& C = Halls->halls[static_cast<size_t>(Region->depths().at)];
	const FVector Spot = (Feet - GetHallOrigin()) / 100.0;
	return Spot.X > C.x + Rim && Spot.X < C.x + C.w - Rim && Spot.Y > C.y + Rim && Spot.Y < C.y + C.h - Rim;
}

float UHorizonTownSubsystem::GetInjury() const
{
	if (!Region || Region->playerTown() < 0) { return 0.f; }
	const hz::Town& Town = Region->town(Region->playerTown());
	return Town.player() < 0 ? 0.f : Town.people()[static_cast<size_t>(Town.player())].injury;
}

FString UHorizonTownSubsystem::AfterBattle(bool bStood, int32 Felled, int32 Saved)
{
	if (!Region) { return FString(); }
	++Changes;
	const FString Told = ToF(Region->leaveBattle(bStood, Felled, Saved).text);
	Region->sync();
	return Told;
}

bool UHorizonTownSubsystem::GetMount(int32& OutId, int32* OutKind) const
{
	const hz::Animal* Under = Region ? Region->mount() : nullptr;
	OutId = Under ? Under->id : -1;
	if (Under && OutKind) { *OutKind = static_cast<int32>(Under->kind); }
	return Under != nullptr;
}

float UHorizonTownSubsystem::GetRidePace() const { return Region ? Region->ridePace() : 1.f; }
FString UHorizonTownSubsystem::Ride(int32 Id) { return Region ? ToF(Region->ride(Id).text) : FString(); }

bool UHorizonTownSubsystem::GetPet(int32 Id, FString& OutName, FString& OutDeed) const
{
	const hz::Animal* A = Region ? Region->kept().find(Id) : nullptr;
	if (!A) { return false; }
	OutName = ToF(A->name) + TEXT(", ") + ToF(hz::kinGroup(static_cast<int>(A->kind)));
	OutDeed = Region->rideRefusal(Id).empty() ? TEXT("ride") : Region->careRefusal(Id, hz::Care::Sit).empty() ? TEXT("sit with it") : TEXT("look at it");
	return true;
}

FString UHorizonTownSubsystem::Touch(int32 Id)
{
	if (!Region || !Region->kept().find(Id)) { return FString(); }
	if (Region->rideRefusal(Id).empty()) { return Ride(Id); }
	if (Region->careRefusal(Id, hz::Care::Sit).empty()) { ++Changes; return ToF(Region->careFor(Id, hz::Care::Sit).text); }
	return ToF(Region->animalText(Id));
}

TArray<FString> UHorizonTownSubsystem::GetChronicle(int32 Max) const
{
	TArray<FString> Out;
	const hz::Town* Town = GetTown();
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
	if (!Region) { return; }
	const std::vector<uint8_t> Bytes = Region->save();
	OutBytes.Append(Bytes.data(), static_cast<int32>(Bytes.size()));
}

bool UHorizonTownSubsystem::LoadTown(const TArray<uint8>& Bytes)
{
	TUniquePtr<hz::Region> Loaded = MakeUnique<hz::Region>();
	if (!Loaded->load(std::vector<uint8_t>(Bytes.GetData(), Bytes.GetData() + Bytes.Num()))) { return false; }
	Offered.Reset();
	++Changes;
	Region = MoveTemp(Loaded);
	LayOut();
	Here = Region->playerTown() >= 0 ? Region->playerTown() : Home;
	PlayerPlace = -1;
	Inside = Hall = -1;
	Doorstep.Reset();
	Attend(false);
	Move.Reset();
	if (!FMath::IsNearlyEqual(Local()->walkMetresPerMinute(), WalkPace())) { Region->setWalkMetresPerMinute(WalkPace()); }  // the day length may have changed since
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
	if (!Region) { return; }
	Fraction += static_cast<double>(DeltaTime) * FMath::Max(0.f, MinutesPerSecond);
	const int32 Whole = FMath::Min(FMath::FloorToInt32(Fraction), 240);  // never let one frame run away
	if (Whole > 0)
	{
		Region->advance(Whole);
		Survey();
		Attend();
		Listen();
		Fraction = FMath::Frac(Fraction);
		WeatherGround(static_cast<float>(Whole) / 60.f);
	}
	// The night the light did not come on, and the night a dog was seen.
	if (Region->playerTown() >= 0 && Notice.IsEmpty())
	{
		if (!Region->vigil().lit() && !Region->vigil().shown) { Notice = ToF(Region->vigil().opening); Region->spireShown(); }
		else if (Region->omen().state == hz::DogState::Near && !Region->omen().shown) { Notice = ToF(Region->omen().opening); Region->dogShown(); }
	}
	FollowOn();
	// Going in where something was done.
	if (const hz::Town* Town = GetTown(); Town && Notice.IsEmpty() && Region->playerTown() == Here && !Region->playerOutside() && !IsInside() && Town->player() >= 0)
	{
		const hz::Id In = Town->people()[static_cast<size_t>(Town->player())].act.place;
		for (const hz::Case& Of : Region->justice().list)
		{
			if (In < 0 || Of.town != Here || Of.place != In || Scenes.Contains(Of.id) || !Region->fresh(Of)) { continue; }
			bool bMore = false;
			for (const hz::Clue& C : Of.clues) { bMore |= !C.found; }
			if (!bMore) { continue; }
			Scenes.Add(Of.id);
			Notice = ToF(Region->caseText(Of.id)) + TEXT(" Nobody has swept up since. Look at the door, and at the floor.");
			break;
		}
	}
	if (!Region->campaign().hosts.empty() && !Region->strife().words.empty())
	{
		if (const hz::Word& Last = Region->strife().words.back(); Last.town == Here && Notice.IsEmpty() && ToF(Last.text) != WarWord) { WarWord = Notice = ToF(Last.text); }
	}
	if (const std::vector<hz::Forebear>& Line = Region->life().line; static_cast<int32>(Line.size()) > Lives)
	{
		Lives = static_cast<int32>(Line.size());
		Notice = FString::Printf(TEXT("%s %s. You are %s now."), *ToF(Line.back().name), Line.back().died ? TEXT("has died") : TEXT("has stepped aside"), *ToF(Line.back().heir));
	}
}

TStatId UHorizonTownSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHorizonTownSubsystem, STATGROUP_Tickables);
}
