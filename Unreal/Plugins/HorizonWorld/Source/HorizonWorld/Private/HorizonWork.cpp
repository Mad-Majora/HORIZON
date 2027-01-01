#include "HorizonWork.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HorizonClay.h"
#include "HorizonShapes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "horizon/town.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(HorizonWork)

namespace
{
using namespace hz::labour;
constexpr float HandReach = 130.f;
FString Words(const char* Text) { return FString(UTF8_TO_TCHAR(Text)); }
FVector Cm(const V3& At) { return FVector(At.x, At.y, At.z) * 100.0; }

/** What each kind of dust looks like: its two colours, its size in centimetres, how hard it flies and how long it lasts. */
struct FDust { V3 One, Other; float Size, Speed, Life; int32 Count; bool bGlows, bFalls; };
const FDust Dusts[] = {
	{ {}, {}, 0, 0, 0, 0, false, false },
	{ { 1, 0.55f, 0.15f }, { 1, 0.85f, 0.5f }, 0.5f, 330, 0.55f, 26, true, true },          // sparks
	{ { 0.62f, 0.58f, 0.5f }, { 0.5f, 0.46f, 0.38f }, 0.7f, 90, 1.1f, 22, false, false },   // flour
	{ { 0.4f, 0.25f, 0.12f }, { 0.55f, 0.4f, 0.22f }, 1.3f, 230, 0.8f, 14, false, true },   // chips
	{ { 0.09f, 0.055f, 0.03f }, { 0.14f, 0.09f, 0.045f }, 1.8f, 190, 0.7f, 16, false, true },  // earth
	{ { 0.25f, 0.33f, 0.36f }, { 0.4f, 0.48f, 0.5f }, 0.8f, 170, 0.6f, 20, false, true },   // water
	{ { 0.9f, 0.8f, 0.55f }, { 0.6f, 0.7f, 0.9f }, 0.35f, 70, 0.7f, 9, true, false },       // a glint
};
static_assert(UE_ARRAY_COUNT(Dusts) == static_cast<int32>(Dust::Count), "Every kind of dust needs a look");
}

AHorizonWork::AHorizonWork()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;  // after the player has moved, so that the tool does not trail behind
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
	Flying = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Flying"));
	Flying->SetupAttachment(RootComponent);
	Flying->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flying->SetCastShadow(false);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->SetLightColor(FLinearColor(1.f, 0.6f, 0.28f));
	Light->SetAttenuationRadius(500.f);
	Light->SetCastShadows(false);
	Light->SetVisibility(false);
}

void AHorizonWork::BeginPlay()
{
	Super::BeginPlay();
	Dice.Initialize(7);
	auto Load = [](const TCHAR* Path) { return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };
	Paint = Load(TEXT("/Game/Horizon/M_Leaf.M_Leaf"));
	if (UMaterialInterface* Base = Load(TEXT("/Game/Horizon/M_Moon.M_Moon")))
	{
		Glow = UMaterialInstanceDynamic::Create(Base, this);
		Glow->SetScalarParameterValue(TEXT("Flat"), 1.f);
		Glow->SetScalarParameterValue(TEXT("Strength"), 70.f);
	}
	for (int32 I = 0; I < static_cast<int32>(Tool::Count); ++I)
	{
		UProceduralMeshComponent* Made = nullptr;
		if (const Mesh Shape = hz::labour::shape(static_cast<Tool>(I)); !Shape.faces.empty())
		{
			Made = NewObject<UProceduralMeshComponent>(this);
			Made->SetupAttachment(RootComponent);
			Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Made->SetCastShadow(false);  // it would fall across whatever the player is looking at
			Made->SetVisibility(false);
			Made->RegisterComponent();
			HorizonShapes::Lay(Made, Shape, Paint, false);
		}
		Tools.Add(Made);
	}
}

const hz::labour::Step* AHorizonWork::Current() const
{
	if (Post.Place < 0) { return nullptr; }
	const std::vector<hz::labour::Step>& All = craft(static_cast<hz::BizKind>(Post.Trade));
	return All.empty() ? nullptr : &All[static_cast<size_t>(Step) % All.size()];
}

int32 AHorizonWork::GetStepCount(int32 Trade) { return static_cast<int32>(craft(static_cast<hz::BizKind>(Trade)).size()); }
float AHorizonWork::GetMark() const { return Bout.mark(); }
void AHorizonWork::GetAim(float& Low, float& High) const { Low = Bout.low(); High = Bout.high(); }
bool AHorizonWork::GetSpot(FVector& Out) const { Out = Origin + Cm(Spot.at); return bSpot; }

void AHorizonWork::Choose(const FVector& Feet)
{
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const hz::Town* Town = Sim ? Sim->GetTown() : nullptr;
	const hz::labour::Step* Now = Current();
	const bool bHad = bSpot;
	const FVector Was = Cm(Spot.at);
	bSpot = false;
	if (!Town || !Now) { return; }
	Origin = Sim->GetTownOrigin(Sim->GetTownIndex());
	// Indoors, whatever is nearest. Outside, a little further along each time.
	double Least = 1e12;
	for (const hz::labour::Spot& Each : spots(*Town, Post.Place, static_cast<hz::BizKind>(Post.Trade), *Now))
	{
		const FVector At = Cm(Each.at), Local = Feet - Origin;
		double Far = FVector::Dist2D(At, Local) + 4.0 * FMath::Abs(At.Z - Local.Z);
		if (Now->at == hz::FurnKind::Count && bOn && bHad && FVector::Dist2D(At, Was) < 150.0) { Far += 1500.0; }
		if (Far < Least) { Least = Far; Spot = Each; bSpot = true; }
	}
}

void AHorizonWork::Stop(const FString& Why)
{
	bOn = bNear = false;
	Bout = hz::labour::Bout();
	Carried = Tool::None;
	Step = 0;
	Care = 0.f;
	Next.Reset();
	Prompt.Reset();
	if (!Why.IsEmpty()) { Word = Why; }
}

void AHorizonWork::Begin()
{
	const hz::labour::Step* Now = Current();
	if (!Now) { return; }
	if (!bOn) { bOn = true; Pieces = 0; }
	Bout.begin(*Now, Post.Skill);
	Carried = Tool::None;
	if (Now->move == Move::Carry) { Bout.press(); Land(); }
}

bool AHorizonWork::Press()
{
	if (Bout.going)
	{
		if (Bout.press()) { Land(); }
		return true;
	}
	if (!bNear) { return false; }
	Begin();
	if (Bout.going && Bout.step.move == Move::Hold) { Bout.press(); }
	return true;
}

void AHorizonWork::Release() { if (Bout.release()) { Land(); } }

void AHorizonWork::Land()
{
	Swing = 0.f;
	if (Bout.step.move != Move::Carry) { Burst(Bout.step, Bout.last); }
	if (!Bout.over()) { return; }
	Care += Bout.care();
	const Tool Had = Bout.step.move == Move::Carry ? Bout.step.tool : Tool::None;
	Bout = hz::labour::Bout();
	Carried = Had;
	bSpot = bNear = false;
	UntilLook = 0.f;
	const int32 Whole = static_cast<int32>(craft(static_cast<hz::BizKind>(Post.Trade)).size());
	if (++Step < Whole) { return; }
	// One whole piece of work is done.
	Step = 0;
	++Pieces;
	const float How = Care / static_cast<float>(Whole);
	Care = 0.f;
	if (UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>()) {
		Word = Sim->WorkByHand(FMath::Clamp(Whole * 10, 10, 30), How);
		// The day may be over, or the shop may have shut meanwhile.
		const int32 Trade = Post.Trade;
		const bool bMore = Sim->GetPost(Origin + Cm(Spot.at), Post);
		if (!bMore && !Post.Refusal.IsEmpty()) { const FString Said = Word + TEXT(" ") + Post.Refusal; Stop(Said); }
		if (Post.Trade != Trade) { Stop(Word); }
	}
}

void AHorizonWork::Burst(const hz::labour::Step& Of, float How)
{
	const FDust& Look = Dusts[static_cast<int32>(Of.dust)];
	const FVector At = Origin + Cm(Spot.at) + FVector(0, 0, 3);
	const int32 Count = FMath::RoundToInt32(Look.Count * (0.35f + 0.65f * How));
	for (int32 I = 0; I < Count && Specks.Num() < 160; ++I)
	{
		const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Up = Dice.FRandRange(0.25f, 1.f), Fast = Look.Speed * Dice.FRandRange(0.4f, 1.1f);
		const float Mix = Dice.FRand();
		Specks.Add({ At, FVector(FMath::Cos(Turn) * (1.f - Up * 0.5f), FMath::Sin(Turn) * (1.f - Up * 0.5f), Up) * Fast, Look.Size * Dice.FRandRange(0.6f, 1.5f), 0.f, Look.Life * Dice.FRandRange(0.6f, 1.2f), Look.One * (1.f - Mix) + Look.Other * Mix, Look.bGlows, Look.bFalls });
	}
	if (Look.bGlows) { Shining = How; Flash = At + FVector(0, 0, 25); }
}

void AHorizonWork::DrawFlying(float DeltaTime)
{
	Mesh Plain, Bright;
	SetActorLocation(Origin);
	auto Cube = [](Mesh& To, const FVector& At, float Size, const V3& Colour)
	{
		const V3 Middle{ static_cast<float>(At.X / 100.0), static_cast<float>(At.Y / 100.0), static_cast<float>(At.Z / 100.0) };
		const float R = Size / 100.f;
		const V3 Points[] = { { R, 0, 0 }, { -R, 0, 0 }, { 0, R, 0 }, { 0, -R, 0 }, { 0, 0, R }, { 0, 0, -R } };
		const int32 First = static_cast<int32>(To.at.size());
		for (const V3& P : Points) { To.at.push_back(Middle + P); To.out.push_back(P * (1.f / R)); To.colour.push_back(Colour); }
		for (const int32 Top : { 4, 5 }) { for (const int32 Side : { 0, 1 }) { for (const int32 Edge : { 2, 3 }) { hz::clay::face(To, First + Side, First + Edge, First + Top); } } }
	};
	const double Floor = Cm(Spot.low).Z + 2.0;
	for (int32 I = Specks.Num() - 1; I >= 0; --I)
	{
		FSpeck& S = Specks[I];
		S.Age += DeltaTime;
		if (S.Age >= S.Life) { Specks.RemoveAtSwap(I); continue; }
		if (S.bFalls) { S.Speed.Z -= 980.0 * DeltaTime; } else { S.Speed *= FMath::Exp(-3.0 * DeltaTime); }
		S.At += S.Speed * DeltaTime;
		FVector Local = S.At - Origin;
		if (Local.Z < Floor && S.Speed.Z < 0.0) { Local.Z = Floor; S.At.Z = Origin.Z + Floor; S.Speed *= FVector(0.5, 0.5, -0.3); }
		Cube(S.bGlows ? Bright : Plain, Local, S.Size * (1.f - S.Age / S.Life), S.Colour);
	}
	// A mote of light hangs where the next thing is to be done.
	if (bSpot && !Bout.going && (bOn || bNear) && !bStaged)
	{
		const double Time = GetWorld()->GetTimeSeconds();
		Cube(Bright, Cm(Spot.at) + FVector(0, 0, 42.0 + 4.0 * FMath::Sin(Time * 2.2)), 2.2f + 0.4f * static_cast<float>(FMath::Sin(Time * 3.1)), { 1.f, 0.7f, 0.3f });
	}
	Flying->ClearAllMeshSections();
	if (!Plain.faces.empty()) { HorizonShapes::Lay(Flying, Plain, Paint, false); }
	if (!Bright.faces.empty() && Glow) { HorizonShapes::Lay(Flying, Bright, Glow, false); }
	Shining = bStaged ? Shining : Shining * FMath::Exp(-DeltaTime * 7.f);
	Light->SetVisibility(Shining > 0.02f);
	if (Shining > 0.02f) { Light->SetWorldLocation(Flash); Light->SetIntensity(350.f * Shining); }
}

void AHorizonWork::HoldTool(const FVector& Eye, const FRotator& View)
{
	const Tool Which = Bout.going ? Bout.step.tool : Carried;
	for (int32 I = 0; I < Tools.Num(); ++I) { if (Tools[I]) { Tools[I]->SetVisibility(I == static_cast<int32>(Which)); } }
	UProceduralMeshComponent* Held = Tools.IsValidIndex(static_cast<int32>(Which)) ? Tools[static_cast<int32>(Which)].Get() : nullptr;
	if (!Held) { return; }
	const bool bLong = Which == Tool::Spade || Which == Tool::Broom || Which == Tool::Axe;
	// Down in a blink, and slowly up again. While something is held, it tips further and further.
	const float Down = Bout.going && Bout.step.move == Move::Hold ? Bout.mark() * 0.7f : Swing < 0.07f ? Swing / 0.07f : FMath::Exp(-(Swing - 0.07f) * 6.f);
	const float Breath = static_cast<float>(FMath::Sin(GetWorld()->GetTimeSeconds() * 1.7)) * 0.6f;
	const FRotationMatrix Look(View);
	const bool bSack = Which == Tool::Sack && Carried == Tool::Sack;
	const FVector Hand = Eye + Look.TransformVector(bSack ? FVector(48, 20, -42 + Breath) : bLong ? FVector(58 + 10 * Down, 24 - 8 * Down, -38 - 10 * Down + Breath) : FVector(46 + 14 * Down, 22 - 9 * Down, -24 - 9 * Down + Breath));
	const FRotator Lean(bSack ? 0.f : bLong ? 24.f - 62.f * Down : 16.f - 92.f * Down, bSack ? 0.f : -14.f, bSack ? 0.f : 8.f);
	Held->SetWorldLocationAndRotation(Hand, (Look.ToQuat() * Lean.Quaternion()).Rotator());
}

bool AHorizonWork::Stage(int32 Place, int32 Trade, int32 Number, const FVector& Eye, const FRotator& View)
{
	Stop(FString());
	Specks.Reset();
	bStaged = Place >= 0;
	Shining = 0.f;
	Post = FHorizonPost();
	if (!bStaged) { bSpot = false; return false; }
	Post.Place = Place;
	Post.Trade = Trade;
	Post.Skill = 60.f;
	Step = Number;
	Choose(Eye);
	const hz::labour::Step* Now = Current();
	if (!Now || !bSpot) { return false; }
	Bout.begin(*Now, 60.f);
	Burst(*Now, 1.f);
	Shining = 1.f;
	for (FSpeck& S : Specks) { S.Life += 10.f; }
	DrawFlying(0.09f);
	Swing = 0.07f;
	HoldTool(Eye, View);
	return true;
}

void AHorizonWork::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bStaged) { return; }
	const UHorizonTownSubsystem* Sim = GetWorld()->GetSubsystem<UHorizonTownSubsystem>();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Body = Player ? Player->GetPawn() : nullptr;
	if (!Sim || !Body) { return; }
	const FVector Feet = Body->GetActorLocation() - FVector(0, 0, Body->GetDefaultHalfHeight());
	FVector Eye;
	FRotator View;
	Player->GetPlayerViewPoint(Eye, View);

	UntilLook -= DeltaTime;
	if (UntilLook <= 0.f)
	{
		UntilLook = 0.4f;
		const int32 Was = Post.Place;
		const bool bPost = Sim->GetPost(Feet, Post);
		if (bOn && !bPost) { Stop(Post.Refusal.IsEmpty() ? FString(TEXT("You put your things down.")) : Post.Refusal); }
		if (!bPost) { bSpot = false; }
		else if (!bSpot || !bOn || Was != Post.Place) { Choose(Feet); }
	}
	if (Bout.going && Bout.tick(DeltaTime)) { Land(); }
	Swing += DeltaTime;

	// Within arm's length of it, on the same floor, and more or less looking that way.
	const hz::labour::Step* Now = Current();
	const FVector Low = Origin + Cm(Spot.low), High = Origin + Cm(Spot.high), Middle = Origin + Cm(Spot.at);
	const FVector Closest(FMath::Clamp(Feet.X, Low.X, High.X), FMath::Clamp(Feet.Y, Low.Y, High.Y), Feet.Z);
	const double Off = FVector::Dist2D(Closest, Feet);
	const FVector Ahead = FVector(View.Vector().X, View.Vector().Y, 0).GetSafeNormal(), Toward = FVector(Middle.X - Feet.X, Middle.Y - Feet.Y, 0);
	const bool bLooks = Toward.Size() < 70.0 || (Toward.GetSafeNormal() | Ahead) > 0.55;
	const bool bClose = bSpot && Now && Off < HandReach && FMath::Abs(Feet.Z - Low.Z) < 130.0;
	if (Bout.going && (!bSpot || Off > HandReach + 90.0)) { Bout = hz::labour::Bout(); }  // walked off in the middle of it
	bNear = bClose && bLooks && !Bout.going;
	Prompt.Reset();
	Next.Reset();
	if (Now && Bout.going) { Prompt = Words(Now->what); }
	else if (Now && bNear) { Prompt = (bOn ? FString() : FString(TEXT("start work: "))) + Words(Now->what); }
	if (Now && bOn && bSpot && !Bout.going && !bNear) { Next = FString::Printf(TEXT("Next: %s, at %s"), *Words(Now->what), *Words(Now->where)); }
	DrawFlying(DeltaTime);
	HoldTool(Eye, View);
}
