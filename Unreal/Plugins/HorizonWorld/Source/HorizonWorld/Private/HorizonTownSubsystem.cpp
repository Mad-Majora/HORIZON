#include "HorizonTownSubsystem.h"

#include "Stats/Stats.h"
#include "horizon/town.h"

// The generated code destroys the TUniquePtr<hz::Town>, so it has to be compiled here, where Town is a complete type.
#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonTownSubsystem)

namespace
{
FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
bool IsPerson(const hz::Town& T, int32 Id) { return Id >= 0 && Id < static_cast<int32>(T.people().size()); }
FVector ToUnreal(const hz::PersonView& V) { return FVector(V.pos.x * 100.0, V.pos.y * 100.0, V.floor * static_cast<double>(UHorizonTownSubsystem::FloorHeight)); }
}

UHorizonTownSubsystem::UHorizonTownSubsystem() = default;
UHorizonTownSubsystem::~UHorizonTownSubsystem() = default;

void UHorizonTownSubsystem::CreateTown(int64 Seed, bool bPeopleAge)
{
	hz::TownConfig Config;
	Config.seed = static_cast<uint64_t>(Seed);
	Config.aging = bPeopleAge;
	Town = MakeUnique<hz::Town>(Config);
	Town->addPlayer("Traveller", "");
	Town->advance(hz::hm(8));
	Fraction = 0.0;
}

bool UHorizonTownSubsystem::HasTown() const { return Town.IsValid(); }
FString UHorizonTownSubsystem::GetTownName() const { return Town ? ToF(Town->name()) : FString(); }
float UHorizonTownSubsystem::GetHour() const { return Town ? static_cast<float>((static_cast<double>(Town->now() % hz::kDay) + Fraction) / 60.0) : 0.f; }
void UHorizonTownSubsystem::SkipDays(int32 Days) { if (Town && Days > 0) { Town->advance(Days * hz::kDay); } }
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
	Fraction = 0.0;
	return true;
}

void UHorizonTownSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Town) { return; }
	Fraction += static_cast<double>(DeltaTime) * FMath::Max(0.f, MinutesPerSecond);
	const int32 Whole = FMath::Min(FMath::FloorToInt32(Fraction), 240);  // never let one frame run away
	if (Whole > 0) { Town->advance(Whole); Fraction = FMath::Frac(Fraction); }
}

TStatId UHorizonTownSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHorizonTownSubsystem, STATGROUP_Tickables);
}
