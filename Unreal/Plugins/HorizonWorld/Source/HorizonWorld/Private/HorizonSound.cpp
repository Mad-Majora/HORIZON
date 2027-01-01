#include "HorizonSound.h"

#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonCountry.h"
#include "HorizonKept.h"
#include "HorizonReact.h"
#include "HorizonReactor.h"
#include "HorizonTownSubsystem.h"
#include "HorizonWork.h"
#include "Sound/SoundWaveProcedural.h"
#include "horizon/region.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonSound)

using hz::noise::Bed;
using hz::noise::Hit;

namespace
{
constexpr int32 VoiceCount = 20;

TArray<uint8> Packed(const std::vector<float>& From)
{
	TArray<uint8> Out;
	Out.SetNumUninitialized(static_cast<int32>(From.size()) * 2);
	int16* To = reinterpret_cast<int16*>(Out.GetData());
	for (size_t I = 0; I < From.size(); ++I) { To[I] = static_cast<int16>(FMath::Clamp(From[I], -1.f, 1.f) * 32000.f); }
	return Out;
}
}

AHorizonSound::AHorizonSound()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AHorizonSound::BeginPlay()
{
	Super::BeginPlay();
	// This takes about a second, so it happens beside the game.
	Coming = Async(EAsyncExecution::ThreadPool, []
	{
		TSharedPtr<FLibrary, ESPMode::ThreadSafe> Made = MakeShared<FLibrary, ESPMode::ThreadSafe>();
		for (int32 I = 0; I < hz::noise::Beds; ++I) { Made->Beds[I] = MakeShared<FSamples, ESPMode::ThreadSafe>(Packed(hz::noise::bed(static_cast<Bed>(I)))); }
		for (int32 I = 0; I < hz::noise::Hits; ++I) { for (int32 T = 0; T < hz::noise::Takes; ++T) { Made->Hits[I][T] = Packed(hz::noise::hit(static_cast<Hit>(I), T)); } }
		return Made;
	});
}

void AHorizonSound::EndPlay(const EEndPlayReason::Type Reason)
{
	for (UAudioComponent* C : Round) { if (C) { C->Stop(); } }
	for (UAudioComponent* C : Voices) { if (C) { C->Stop(); } }
	Super::EndPlay(Reason);
}

USoundWaveProcedural* AHorizonSound::MakeWave()
{
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(hz::noise::Rate);
	Wave->NumChannels = 1;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Waves.Add(Wave);
	return Wave;
}

void AHorizonSound::Start()
{
	bReady = true;
	Busy.SetNum(VoiceCount);
	for (int32 I = 0; I < VoiceCount; ++I)
	{
		UAudioComponent* C = NewObject<UAudioComponent>(this);
		C->SetupAttachment(RootComponent);
		C->bAutoActivate = false;
		C->bAutoDestroy = false;
		C->bOverrideAttenuation = true;
		C->AttenuationOverrides.bAttenuate = true;
		C->AttenuationOverrides.bSpatialize = true;
		C->AttenuationOverrides.AttenuationShapeExtents = FVector(250.0, 0.0, 0.0);
		C->SetSound(MakeWave());
		C->RegisterComponent();
		Voices.Add(C);
	}
	for (int32 I = 0; I < hz::noise::Beds; ++I)
	{
		UAudioComponent* C = NewObject<UAudioComponent>(this);
		C->SetupAttachment(RootComponent);
		C->bAutoActivate = false;
		C->bAutoDestroy = false;
		C->bAllowSpatialization = false;
		USoundWaveProcedural* Wave = MakeWave();
		const TSharedPtr<FSamples, ESPMode::ThreadSafe> Samples = Library->Beds[I];
		// It asks for more whenever it runs out, from the thread that mixes the sound.
		Wave->OnSoundWaveProceduralUnderflow.BindLambda([Samples](USoundWaveProcedural* Empty, int32) { Empty->QueueAudio(Samples->GetData(), Samples->Num()); });
		C->SetSound(Wave);
		C->RegisterComponent();
		Round.Add(C);
	}
}

void AHorizonSound::Play(Hit Which, const FVector& At, float Volume, float Reach, float Pitch)
{
	++Heard[static_cast<int32>(Which)];
	if (!bReady) { return; }
	const double Time = GetWorld()->GetTimeSeconds();
	int32 Free = INDEX_NONE;
	for (int32 I = 0; I < Busy.Num() && Free == INDEX_NONE; ++I) { if (Busy[I].Until <= Time) { Free = I; } }
	if (Free == INDEX_NONE || Volume * Loudness < 0.01f || bMute) { return; }
	const FSamples& Samples = Library->Hits[static_cast<int32>(Which)][FMath::RandHelper(hz::noise::Takes)];
	USoundWaveProcedural* Wave = Waves[Free];
	UAudioComponent* C = Voices[Free];
	C->Stop();
	Wave->ResetAudio();
	Wave->QueueAudio(Samples.GetData(), Samples.Num());
	C->SetWorldLocation(At);
	C->AttenuationOverrides.FalloffDistance = Reach;
	C->SetVolumeMultiplier(Volume * Loudness);
	C->SetPitchMultiplier(Pitch * FMath::FRandRange(0.95f, 1.06f));
	C->Play();
	Busy[Free].Until = Time + Samples.Num() / (2.0 * hz::noise::Rate) / (Pitch * 0.95) + 0.1;
}

// What goes on and on, and how loud it is from here.
void AHorizonSound::LookAround(const FVector& Eye, const FVector& Feet, float Speed)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const FHorizonWeather Sky = Sim->GetWeather();
	const bool bInside = Sim->IsInside();
	FHitResult Roof;
	bCovered = bInside || (Sim->GetDistanceToTown(Eye) < 0.f && GetWorld()->LineTraceSingleByChannel(Roof, Eye, Eye + FVector(0, 0, 1500), ECC_Visibility));
	const float X = static_cast<float>(Eye.X / 100.0), Y = static_cast<float>(Eye.Y / 100.0), Out = bInside ? Sim->GetShelter(Eye) > 0.5f ? 0.05f : 0.6f : bCovered ? 0.35f : 1.f;
	const float High = FMath::Clamp(static_cast<float>(Eye.Z - Sim->GetLandHeight(Eye)) / 4000.f, 0.f, 1.f) * (bInside ? 0.f : 1.f), HourNow = Sim->GetHour();
	float Woods = 0.f;
	for (int32 I = 0; I < 6 && !bInside; ++I) { Woods += Sim->GetTreeChance(Eye + FRotator(0, I * 60, 0).Vector() * 900.0) / 6.f; }
	auto Set = [this](Bed Which, float Volume) { Wanted[static_cast<int32>(Which)] = FMath::Clamp(Volume, 0.f, 1.f); };
	Set(Bed::Wind, (0.1f + 0.6f * Sky.Wind + 0.3f * High + (bCovered ? 0.f : FMath::Clamp((Speed - 700.f) / 2500.f, 0.f, 0.5f))) * Out);
	Set(Bed::Leaves, FMath::Min(1.f, Woods * 3.f) * (0.08f + 0.6f * Sky.Wind) * Out);
	Set(Bed::Rain, Sky.bSnow ? 0.f : Sky.Rain * 0.8f * FMath::Min(1.f, Out * 1.3f));
	const float Water = Sim->GetCountry() ? Sim->GetCountry()->toWater(X, Y) : 1000.f, Above = static_cast<float>(Eye.Z - Sim->GetWaterHeight(Eye)) / 100.f;
	Set(Bed::River, 0.55f * FMath::Square(FMath::Clamp(1.f - FMath::Max(0.f, Water) / 45.f, 0.f, 1.f)) * (Water < 10.f ? FMath::Clamp(1.5f - Above / 30.f, 0.f, 1.f) : 1.f) * Out);

	float Burns = 0.f;
	int32 Near = 0;
	const hz::Town* Town = Sim->GetTown();
	if (Town && !bInside)
	{
		const FVector Origin = Sim->GetTownOrigin(Sim->GetTownIndex());
		for (const hz::Place& Pl : Town->places())
		{
			if (Pl.fire <= 0.f) { continue; }
			const FVector At = Origin + FVector(Pl.tx + Pl.tw / 2.0, Pl.ty + Pl.th / 2.0, 1.0) * (hz::kTile * 100.0);
			Burns = FMath::Max(Burns, (0.3f + 0.7f * Pl.fire) * FMath::Square(FMath::Clamp(1.f - static_cast<float>(FVector::Dist(At, Eye)) / 7000.f, 0.f, 1.f)));
		}
		for (const FHorizonStanding& P : Sim->GetStanding())
		{
			if (FVector::DistSquared(P.Location, Eye) < FMath::Square(2200.0) && Town->people()[static_cast<size_t>(P.Id)].act.kind != hz::Act::Sleep) { ++Near; }
		}
	}
	if (React.IsValid()) { Burns = FMath::Min(1.f, Burns + 0.5f * React->GetBlaze(Eye, 1200.f)); }
	Set(Bed::Fire, bInside && Sim->GetTorchlight() > 0 ? 0.1f : Burns);
	Set(Bed::Voices, Near < 5 ? 0.f : 0.45f * FMath::Min(1.f, (Near - 4) / 40.f));
	const bool bNight = HourNow > 20.5f || HourNow < 4.5f;
	Set(Bed::Crickets, bNight && Sky.Temperature > 9.f && Sky.Rain < 0.2f ? 0.3f * Out * (Sim->GetDistanceToTown(Feet) < 0.f ? 0.35f : 1.f) * (1.f - High) : 0.f);
}

void AHorizonSound::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bReady)
	{
		if (!Coming.IsValid() || !Coming.IsReady()) { return; }
		Library = Coming.Get();
		Start();
	}
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const APlayerController* Mind = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Mind ? Mind->GetPawn() : nullptr;
	if (!Sim || !Sim->HasTown() || !Pawn) { return; }
	FVector Eye;
	FRotator View;
	Mind->GetPlayerViewPoint(Eye, View);
	const FVector Feet = Pawn->GetActorLocation() - FVector(0, 0, 90);
	const float Speed = static_cast<float>(Pawn->GetVelocity().Size());
	const bool bInside = Sim->IsInside();
	if (!Kept.IsValid()) { if (const TActorIterator<AHorizonKept> Found(GetWorld()); Found) { Kept = *Found; } }
	if (!Work.IsValid()) { if (const TActorIterator<AHorizonWork> Found(GetWorld()); Found) { Work = *Found; } }

	if (!React.IsValid()) { if (const TActorIterator<AHorizonReact> Found(GetWorld()); Found) { React = *Found; } }

	UntilLook -= DeltaTime;
	if (UntilLook <= 0.f) { UntilLook = 0.3f; LookAround(Eye, Feet, Speed); }
	for (int32 I = 0; I < hz::noise::Beds; ++I)
	{
		Now[I] = FMath::FInterpTo(Now[I], bMute ? 0.f : Wanted[I], DeltaTime, 2.f);
		UAudioComponent* C = Round[I];
		if (Now[I] > 0.005f)
		{
			if (!C->IsPlaying()) { C->Play(); }
			C->SetVolumeMultiplier(Now[I] * Loudness);
		}
		else if (C->IsPlaying()) { C->Stop(); }
	}

	// The player's own feet, or those of whatever they ride.
	int32 Mount = -1, MountKind = 0;
	const bool bRides = Sim->GetMount(Mount, &MountKind), bWings = bRides && MountKind == static_cast<int32>(hz::Kin::Gryphon);
	const float Land = Sim->GetLandHeight(Feet), Water = Sim->GetWaterHeight(Feet), Snow = Sim->GetSnowCover();
	const bool bInTown = Sim->GetDistanceToTown(Feet) < 0.f, bSwims = !bInside && !bInTown && Feet.Z < Water - 90.f;
	const double Floor = Sim->GetTownOrigin(Sim->GetTownIndex()).Z;
	const bool bGround = bInside || (bInTown ? FMath::Abs(Pawn->GetVelocity().Z) < 60.0 : Feet.Z < FMath::Max(Land, Water) + 60.f);
	if (bSwims && !bWet) { Play(Hit::Splash, Feet, 0.7f, 3000.f); }
	bWet = bSwims;
	if (FVector::DistSquared(Feet, LastFeet) > 1e6) { LastFeet = Feet; Walked = 0.f; }
	Walked += static_cast<float>(FVector::Dist2D(Feet, LastFeet));
	LastFeet = Feet;
	const bool bLands = bAir && bGround;
	bAir = !bGround;
	if (const float Stride = bRides ? 75.f : Speed > 400.f ? 125.f : 78.f; bGround && !bSwims && (bLands || Walked > Stride))
	{
		Walked = 0.f;
		const bool bIndoors = !bInside && bInTown && bCovered && Feet.Z > Floor - 6.0;
		const Hit Foot = !bInside && !bInTown && Water > Land + 6.f ? Hit::StepWater : bRides && !bWings ? Hit::Hoof : bInside ? Hit::StepStone : bIndoors ? Hit::StepWood : Snow > 0.35f ? Hit::StepSnow : bInTown ? Hit::StepStone : Hit::Step;
		Play(Foot, Feet, (bRides ? 0.5f : Speed > 400.f ? 0.42f : 0.26f) * (bLands ? 1.6f : 1.f), 2000.f);
	}
	else if (!bGround || bSwims) { Walked = 0.f; }

	// A piece of work in the player's own hands.
	if (Work.IsValid())
	{
		const int32 Done = Work->GetBout().done;
		if (Done > Strokes)
		{
			FHorizonPost Post;
			Play(Sim->GetPost(Feet, Post) && Post.Trade == static_cast<int32>(hz::BizKind::Smithy) ? Hit::Anvil : Hit::Hammer, Eye + View.Vector() * 90.0, 0.6f, 2500.f);
		}
		Strokes = Done;
	}
	if (const FHorizonSpell& Spell = Sim->GetSpell(); Spell.Serial != Spells)
	{
		if (Spells >= 0) { Play(Spell.bWorked && Spell.School != static_cast<int32>(hz::School::Dead) && Spell.School != static_cast<int32>(hz::School::Curse) ? Hit::LightMagic : Hit::DarkMagic, Eye + View.Vector() * 120.0, 0.8f, 3000.f); }
		Spells = Spell.Serial;
	}
	if (bInside) { Hour = -1; return; }

	// Townspeople: feet going by, and hammers in the workshops.
	const hz::Town* Town = Sim->GetTown();
	const FVector Origin = Sim->GetTownOrigin(Sim->GetTownIndex());
	UntilStep -= DeltaTime;
	UntilHammer -= DeltaTime;
	if (UntilStep <= 0.f || UntilHammer <= 0.f)
	{
		const bool bStep = UntilStep <= 0.f, bHammer = UntilHammer <= 0.f;
		int32 Walkers = 0, Smiths = 0;
		FVector Walker = Eye, Smith = Eye;
		bool bAnvil = false;
		for (const FHorizonStanding& P : Sim->GetStanding())
		{
			const double Away = FVector::DistSquared(P.Location, Eye);
			if (Away > FMath::Square(4500.0)) { continue; }
			if (P.bWalking && Away < FMath::Square(900.0) && FMath::RandHelper(++Walkers) == 0) { Walker = P.Location; }
			const hz::Person& Who = Town->people()[static_cast<size_t>(P.Id)];
			if (!bHammer || P.bWalking || Who.act.kind != hz::Act::Work || Who.business < 0) { continue; }
			const hz::BizKind Trade = Town->businesses()[static_cast<size_t>(Who.business)].kind;
			if (Trade != hz::BizKind::Smithy && Trade != hz::BizKind::Carpenter && Trade != hz::BizKind::Builder) { continue; }
			if (FMath::RandHelper(++Smiths) == 0) { Smith = P.Location + FVector(0, 0, 90); bAnvil = Trade == hz::BizKind::Smithy; }
		}
		if (bStep) { UntilStep = 0.52f / FMath::Clamp(static_cast<float>(Walkers), 1.f, 4.f) * FMath::FRandRange(0.85f, 1.15f); if (Walkers) { Play(Snow > 0.35f ? Hit::StepSnow : Hit::StepStone, Walker, 0.16f, 900.f); } }
		if (bHammer) { UntilHammer = FMath::FRand() < 0.15f ? FMath::FRandRange(3.f, 8.f) : FMath::FRandRange(0.6f, 0.9f); if (Smiths) { Play(bAnvil ? Hit::Anvil : Hit::Hammer, Smith, bCovered ? 0.2f : 0.35f, 4500.f); } }
	}

	// The temple bell rings the hours.
	const float Clock = Sim->GetHour();
	if (const int32 Whole = FMath::FloorToInt32(Clock); Whole != Hour)
	{
		if (Hour >= 0 && Town)
		{
			for (const hz::Place& Pl : Town->places())
			{
				if (Pl.kind != hz::PlaceKind::Temple || !Pl.built) { continue; }
				Play(Hit::Bell, Origin + FVector((Pl.tx + Pl.tw / 2.0) * hz::kTile * 100.0, (Pl.ty + Pl.th / 2.0) * hz::kTile * 100.0, 1500.0), bCovered ? 0.3f : 0.6f, 40000.f);
				break;
			}
		}
		Hour = Whole;
	}

	const FHorizonWeather Sky = Sim->GetWeather();
	UntilBird -= DeltaTime;
	if (UntilBird <= 0.f)
	{
		const float Woods = Sim->GetTreeChance(Eye) + Sim->GetTreeChance(Eye + FVector(2500, 0, 0)) + Sim->GetTreeChance(Eye - FVector(2500, 0, 0));
		const bool bDay = Clock > 4.3f && Clock < 20.f;
		UntilBird = bDay ? FMath::FRandRange(1.f, 5.f) / (Clock < 8.f ? 1.6f : 1.f) + (Woods > 0.1f ? 0.f : 5.f) : FMath::FRandRange(18.f, 50.f);
		const FVector At = Eye + FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(900.f, 2600.f) + FVector(0, 0, 500);
		if (Sky.Rain < 0.3f && Sky.Temperature > 2.f && (bDay || (Woods > 0.1f && !bInTown))) { Play(bDay ? Hit::Bird : Hit::Owl, At, (bDay ? 0.3f : 0.45f) * (bCovered ? 0.4f : 1.f), 5000.f); }
	}
	UntilPet -= DeltaTime;
	if (UntilPet <= 0.f)
	{
		UntilPet = FMath::FRandRange(7.f, 22.f);
		int32 Kin = 0;
		FVector At;
		if (Kept.IsValid() && Kept->PickPet(Eye, 4000.0, Kin, At))
		{
			const hz::Kin Kind = static_cast<hz::Kin>(Kin);
			if (Kind == hz::Kin::Dog || Kind == hz::Kin::Wolf) { Play(Hit::Bark, At, 0.4f, 4500.f, Kind == hz::Kin::Wolf ? 0.7f : 1.f); }
			else if (Kind == hz::Kin::Cat) { Play(Hit::Meow, At, 0.25f, 1800.f); }
			else if (Kind == hz::Kin::Horse) { Play(Hit::Neigh, At, 0.35f, 5000.f); }
		}
	}
	UntilThunder -= DeltaTime;
	if (UntilThunder <= 0.f)
	{
		UntilThunder = FMath::FRandRange(14.f, 45.f);
		if (Sky.Rain > 0.72f && !Sky.bSnow) { Play(Hit::Thunder, Eye + FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * 6000.0 + FVector(0, 0, 4000), bCovered ? 0.4f : 0.8f, 60000.f, FMath::FRandRange(0.8f, 1.1f)); }
	}
}
