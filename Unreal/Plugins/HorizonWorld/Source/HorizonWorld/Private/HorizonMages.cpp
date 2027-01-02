#include "HorizonMages.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HorizonFigure.h"
#include "HorizonFolk.h"
#include "HorizonNoise.h"
#include "HorizonSound.h"
#include "HorizonSpell.h"
#include "HorizonThreads.h"
#include "HorizonTownSubsystem.h"
#include "horizon/region.h"

namespace
{
using hz::figure::Pose;
constexpr double Near = 4500.0, Alone = 1300.0;   // centimetres
constexpr float Mildest = -30.f;                  // a town that likes it less than this sees nothing of it in the street

/** Hands together in front of the chest while it gathers, then pushed out and open, then let down. */
Pose Casting(float Seconds, float Time, float Seed)
{
	const Pose Stands = hz::figure::pose(hz::figure::Doing::Stand, 0.f, Time, Seed);
	Pose Arms = Stands;
	const float Out = FMath::SmoothStep(hz::weaving::Gather - 0.25f, hz::weaving::Gather + 0.15f, Seconds);
	for (const int32 I : { Pose::ShoulderL, Pose::ShoulderR }) { Arms.v[static_cast<size_t>(I)] = FMath::Lerp(38.f + 3.f * FMath::Sin(Time * 5.f), 84.f, Out); }
	for (const int32 I : { Pose::ElbowL, Pose::ElbowR }) { Arms.v[static_cast<size_t>(I)] = FMath::Lerp(74.f, 14.f, Out); }
	for (const int32 I : { Pose::OutL, Pose::OutR }) { Arms.v[static_cast<size_t>(I)] = FMath::Lerp(2.f, 9.f, Out); }
	Arms.v[Pose::Nod] = FMath::Lerp(16.f, 0.f, Out);
	Arms.v[Pose::Bend] = 6.f * Out;
	Pose Now = Stands;
	Now.towards(Arms, FMath::SmoothStep(0.f, 0.5f, Seconds) * (1.f - FMath::SmoothStep(hz::weaving::Whole - 1.6f, hz::weaving::Whole - 0.5f, Seconds)));
	return Now;
}
/** On their feet, or near enough, and awake. */
bool CanCast(hz::Act Doing)
{
	using A = hz::Act;
	return Doing == A::Idle || Doing == A::Work || Doing == A::Shop || Doing == A::Visit || Doing == A::Stroll || Doing == A::Chat || Doing == A::Hobby || Doing == A::Chores || Doing == A::SeeHealer || Doing == A::Mourn;
}
}

AHorizonMages::AHorizonMages() { PrimaryActorTick.bCanEverTick = true; }

int32 AHorizonMages::GetCasting() const
{
	int32 N = 0;
	for (const FCast& Each : Casts) { N += Each.Who >= 0; }
	return N;
}

bool AHorizonMages::IsGrown(const UHorizonTownSubsystem& Sim, int32 Id)
{
	const hz::Town* Here = Sim.GetTown();
	return Here && Here->people().size() > static_cast<size_t>(FMath::Max(0, Id)) && Here->age(Here->people()[static_cast<size_t>(FMath::Max(0, Id))]) >= 18;
}

void AHorizonMages::ClearStage()
{
	bStaged = false;
	for (FCast& Each : Casts)
	{
		Each.Who = -1;
		if (AHorizonSpell* Spell = Each.Spell.Get()) { Spell->Stop(); }
	}
}

bool AHorizonMages::Stage(int32 Id, int32 School, float Moment)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	if (!Sim) { return false; }
	for (const FHorizonStanding& P : Sim->GetStanding())
	{
		if (P.Id != Id) { continue; }
		bStaged = Moment >= 0.f;
		return Begin(P, School, {}, Moment);
	}
	return false;
}

bool AHorizonMages::Begin(const FHorizonStanding& Who, int32 School, const TOptional<FVector>& On, float Moment)
{
	FCast* Free = nullptr;
	for (FCast& Each : Casts)
	{
		if (Each.Who == Who.Id) { return false; }
		if (Each.Who < 0 && !Free) { Free = &Each; }
	}
	if (!Free) { return false; }
	AHorizonSpell* Spell = Free->Spell.Get();
	if (!Spell)
	{
		Spell = GetWorld()->SpawnActor<AHorizonSpell>();
		if (!Spell) { return false; }
		Spell->Lend();
		Free->Spell = Spell;
	}
	Free->Who = Who.Id;
	Free->Seconds = FMath::Max(0.f, Moment);
	Free->Held = Moment;
	const FVector To = On ? (*On - Who.Location) * FVector(1, 1, 0) : FVector::ZeroVector;
	Free->Yaw = To.Size() > 40.0 ? static_cast<float>(To.Rotation().Yaw) : Folk.IsValid() ? Folk->GetYaw(Who.Id) : 0.f;
	FHorizonSpell What;
	What.Serial = ++Count;
	What.School = What.Other = School;
	What.bWorked = true;
	What.On = On;
	Spell->Show(What, Who.Location, Free->Yaw, Moment);
	Last = Who.Id;
	if (Sound.IsValid())
	{
		const bool bDark = School == static_cast<int32>(hz::School::Dead) || School == static_cast<int32>(hz::School::Curse);
		Sound->Play(bDark ? hz::noise::Hit::DarkMagic : hz::noise::Hit::LightMagic, Who.Location + FVector(0, 0, 125), 0.6f, 2600.f, FMath::FRandRange(0.95f, 1.1f));
	}
	return true;
}

// Who is near, what they can do, and whether this is the moment for it.
void AHorizonMages::Look(const FVector& Eye)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town& Here = *Sim->GetTown();
	const hz::Magic& Magic = Sim->GetRegion()->magic();
	const TArray<FHorizonStanding>& Everyone = Sim->GetStanding();
	const double Now = GetWorld()->GetTimeSeconds();
	auto Find = [&Everyone](int32 Id) { return Id < 0 ? nullptr : Everyone.FindByPredicate([Id](const FHorizonStanding& P) { return P.Id == Id; }); };

	// What has just been done, by the simulation's own account.
	const std::vector<hz::Event>& Events = Here.events();
	if (Town != Sim->GetTownIndex())
	{
		Town = Sim->GetTownIndex();
		Event = Events.empty() ? -1 : Events.back().id;
		Next.Reset();
	}
	for (size_t I = Events.size(); I-- > 0 && Events[I].id > Event;)
	{
		const hz::Event& E = Events[I];
		if (E.kind != hz::Ev::Wonder || E.origin >= 0 || static_cast<double>(E.t) + 20.0 < Sim->GetMinutes()) { continue; }
		const FHorizonStanding* Who = Find(E.a);
		const FHorizonStanding* On = E.b == E.a ? nullptr : Find(E.b);
		if (!Who || FVector::Dist(Who->Location, Eye) > Near * 1.6 || Here.people()[static_cast<size_t>(E.a)].player) { continue; }
		const bool bBeside = On && FVector::Dist(On->Location, Who->Location) < 900.0;
		if (Begin(*Who, static_cast<int32>(E.amount) % 16, bBeside ? TOptional<FVector>(On->Location) : TOptional<FVector>(), -1.f)) { Next.Add(E.a, Now + 50.0); }
	}
	if (!Events.empty()) { Event = Events.back().id; }

	const size_t T = static_cast<size_t>(Town);
	const float Temper = T < Magic.temper.size() ? Magic.temper[T] : 0.f;
	for (const FHorizonStanding& P : Everyone)
	{
		if (P.bWalking || P.Feasting >= 0 || P.Trying >= 0 || FVector::Dist(P.Location, Eye) > Near) { continue; }
		const hz::Person& Who = Here.people()[static_cast<size_t>(P.Id)];
		const hz::Mage* Mage = Who.player ? nullptr : Magic.find(Who.soul);
		if (!Mage || Mage->strain > 60.f || !CanCast(Who.act.kind) || Here.age(Who) < 14) { continue; }
		double* Due = Next.Find(P.Id);
		if (!Due) { Next.Add(P.Id, Now + FMath::FRandRange(4.0, 22.0)); continue; }
		if (*Due > Now) { continue; }
		const int32 School = static_cast<int32>(Mage->school);
		const bool bDark = Mage->school == hz::School::Dead || Mage->school == hz::School::Curse, bOpen = Mage->renown == hz::Renown::Known && !bDark && Temper > Mildest;
		*Due = Now + FMath::FRandRange(25.0, 60.0);
		const FHorizonStanding* Beside = nullptr;
		double Least = bOpen ? 420.0 : Alone;
		for (const FHorizonStanding& Other : Everyone)
		{
			if (Other.Id == P.Id) { continue; }
			if (const double Far = FVector::Dist(Other.Location, P.Location); Far < Least) { Least = Far; Beside = &Other; }
		}
		// Somebody with a secret looks round first. They do not always look well enough.
		if (!bOpen && (Beside || FVector::Dist(P.Location, Eye) < 500.0)) { continue; }
		if (!Begin(P, School, bOpen && Mage->school == hz::School::Mend && Beside ? TOptional<FVector>(Beside->Location) : TOptional<FVector>(), -1.f)) { continue; }
		if (!bOpen && !Told.Contains(Who.soul))
		{
			Told.Add(Who.soul);
			Word = TEXT("Threads of colour gather at somebody's hands over there. They don't seem to know that you are here.");
		}
	}
}

void AHorizonMages::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Sim || !Sim->GetTown() || !Sim->GetRegion() || !Player) { return; }
	if (!Folk.IsValid()) { if (const TActorIterator<AHorizonFolk> Found(GetWorld()); Found) { Folk = *Found; } }
	if (!Sound.IsValid()) { if (const TActorIterator<AHorizonSound> Found(GetWorld()); Found) { Sound = *Found; } }
	FVector Eye;
	FRotator Unused;
	Player->GetPlayerViewPoint(Eye, Unused);

	const float Time = static_cast<float>(FMath::Fmod(GetWorld()->GetTimeSeconds(), 36000.0));
	for (FCast& Each : Casts)
	{
		if (Each.Who < 0) { continue; }
		if (Each.Held < 0.f) { Each.Seconds += DeltaTime; }
		const int32 Id = Each.Who;
		const FHorizonStanding* P = Sim->GetStanding().FindByPredicate([Id](const FHorizonStanding& Who) { return Who.Id == Id; });
		if (!P || Each.Seconds > hz::weaving::Whole) { Each.Who = -1; continue; }
		if (Folk.IsValid() && !P->bWalking) { Folk->Hold(Id, P->Location, Each.Yaw, Casting(Each.Seconds, Time, static_cast<float>(Id % 97)), 0.f); }
	}
	UntilLook -= DeltaTime;
	if (UntilLook > 0.f || bStaged || Sim->IsInside()) { return; }
	UntilLook = 0.5f;
	Look(Eye);
}
