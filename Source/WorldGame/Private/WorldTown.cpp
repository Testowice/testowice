#include "WorldTown.h"
#include "WorldDiorama.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "WorldCameraPawn.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Misc/CommandLine.h"

namespace
{
	const FLinearColor CarTints[8] = {
		FLinearColor(0.85f, 0.55f, 0.12f), FLinearColor(0.16f, 0.36f, 0.72f), FLinearColor(0.90f, 0.76f, 0.22f), FLinearColor(0.22f, 0.56f, 0.32f),
		FLinearColor(0.62f, 0.62f, 0.66f), FLinearColor(0.86f, 0.84f, 0.78f), FLinearColor(0.50f, 0.28f, 0.58f), FLinearColor(0.18f, 0.60f, 0.64f) };   // v2.9.1 brighter
	const FLinearColor PeopleTints[8] = {
		FLinearColor(0.75f, 0.52f, 0.46f), FLinearColor(0.48f, 0.58f, 0.72f), FLinearColor(0.78f, 0.72f, 0.50f), FLinearColor(0.52f, 0.66f, 0.54f),
		FLinearColor(0.70f, 0.58f, 0.72f), FLinearColor(0.62f, 0.62f, 0.62f), FLinearColor(0.80f, 0.64f, 0.52f), FLinearColor(0.50f, 0.68f, 0.70f) };
	FVector2D RightOf(const FVector2D& D) { return FVector2D(-D.Y, D.X); }
}

AWorldTown::AWorldTown()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FVector2D AWorldTown::Node(int32 I, int32 J) const
{
	return FVector2D(D->RoadsAlongY[I], D->RoadsAlongX[J]) + FVector2D(D->GetActorLocation());
}

AWorldTown::FPiece AWorldTown::MakePiece(const FVector2D& A, const FVector2D& B, const FVector2D& C)
{
	FPiece P{ A, B, C, 0.f };
	FVector2D Last = A;
	for (int32 k = 1; k <= 8; ++k) { const FVector2D Q = Bez(P, k / 8.f); P.Len += FVector2D::Distance(Last, Q); Last = Q; }
	P.Len = FMath::Max(P.Len, 1.f);
	return P;
}

void AWorldTown::BeginPlay()
{
	Super::BeginPlay();
	R.Initialize(2505);
	TActorIterator<AWorldDiorama> It(GetWorld());
	if (!It) return;
	D = *It;
	NX = D->RoadsAlongY.Num();
	NY = D->RoadsAlongX.Num();
	if (NX < 2 || NY < 2) return;
	UWorld* W = GetWorld();

	// cars: on random streets, not too close to each other or to the player's car
	TArray<FVector2D> Taken;
	for (TActorIterator<AWorldCar> Ci(W); Ci; ++Ci) Taken.Add(FVector2D(Ci->GetActorLocation()));
	for (int32 n = 0, Tries = 0; n < NumCars && Tries < 400; ++Tries)
	{
		FCar C;
		C.FromI = R.RandRange(0, NX - 1); C.FromJ = R.RandRange(0, NY - 1);
		const int32 Dk = R.RandRange(0, 3);
		const int32 Di = Dk == 0 ? 1 : Dk == 1 ? -1 : 0, Dj = Dk == 2 ? 1 : Dk == 3 ? -1 : 0;
		C.ToI = C.FromI + Di; C.ToJ = C.FromJ + Dj;
		if (!Valid(C.ToI, C.ToJ)) continue;
		const FVector2D Dir(Di, Dj), A = Node(C.FromI, C.FromJ), B = Node(C.ToI, C.ToJ);
		const float Jh = D->RoadWidth * 0.5f + 120.f;
		const FVector2D S0 = A + Dir * Jh + RightOf(Dir) * Lane, S1 = B - Dir * Jh + RightOf(Dir) * Lane;
		C.Pieces.Add(MakePiece(S0, (S0 + S1) * 0.5f, S1));
		C.T = R.FRandRange(0.1f, 0.8f);
		C.Pos = Bez(C.Pieces[0], C.T);
		C.Dir = Dir;
		bool bFree = true;
		for (const FVector2D& Tk : Taken) if (FVector2D::Distance(Tk, C.Pos) < 2000.f) { bFree = false; break; }
		if (!bFree) continue;
		const float Zs = D->SurfaceZ(C.Pos);
		FTransform T(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), 0), FVector(C.Pos, Zs + AWorldCar::RestBoxZ));
		AWorldCar* A2 = W->SpawnActorDeferred<AWorldCar>(AWorldCar::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!A2) continue;
		A2->bKinematic = true;
		A2->FinishSpawning(T);
		A2->SetTint(CarTints[n % 8]);
		C.Actor = A2;
		C.Speed = Cruise * 0.5f;
		// first turn
		Cars.Add(C);
		Taken.Add(C.Pos);
		++n;
	}
	for (FCar& C : Cars)
	{
		// decide the turn at the end of the first street (PlanNext uses it)
		const FVector2D Dir(C.ToI - C.FromI, C.ToJ - C.FromJ);
		TArray<int32> Opt;
		for (int32 Tn = -1; Tn <= 1; ++Tn)
		{
			const FVector2D D2 = Tn == 0 ? Dir : (Tn > 0 ? RightOf(Dir) : -RightOf(Dir));
			if (Valid(C.ToI + int32(D2.X), C.ToJ + int32(D2.Y))) { Opt.Add(Tn); if (Tn == 0) Opt.Add(Tn); }
		}
		C.Turn = Opt.Num() ? Opt[R.RandRange(0, Opt.Num() - 1)] : 0;
	}

	// walkers: on corners of the pavements
	for (int32 n = 0; n < NumWalkers; ++n)
	{
		FWalker Wk;
		Wk.I = R.RandRange(0, NX - 1); Wk.J = R.RandRange(0, NY - 1);
		Wk.Sx = R.RandBool() ? 1 : -1; Wk.Sy = R.RandBool() ? 1 : -1;
		const FVector2D P = Corner(Wk.I, Wk.J, Wk.Sx, Wk.Sy);
		AWorldPerson* Pe = W->SpawnActor<AWorldPerson>(FVector(P.X, P.Y, D->SurfaceZ(P) + 120.f), FRotator::ZeroRotator);
		if (!Pe) continue;
		Pe->bNpc = true;
		Pe->SetTint(PeopleTints[n % 8]);
		Pe->WalkSpeed = R.FRandRange(190.f, 290.f);
		Pe->Stride = Pe->WalkSpeed * 0.5f;
		// they walk through each other and the mouse does not pick them
		Pe->Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Pe->Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Wk.Actor = Pe;
		NextCorner(Wk);
		Walkers.Add(Wk);
	}
	UE_LOG(LogTemp, Log, TEXT("WORLDTOWN %d cars, %d walkers, %d x %d junctions"), Cars.Num(), Walkers.Num(), NX, NY);
}

void AWorldTown::PlanNext(FCar& C)
{
	// the car has reached the end of the street From -> To: junction curve, then the next street
	const FVector2D Dir(C.ToI - C.FromI, C.ToJ - C.FromJ);
	const FVector2D Dir2 = C.Turn == 0 ? Dir : (C.Turn > 0 ? RightOf(Dir) : -RightOf(Dir));
	const int32 NI = C.ToI + int32(Dir2.X), NJ = C.ToJ + int32(Dir2.Y);
	const FVector2D J = Node(C.ToI, C.ToJ), Nn = Node(NI, NJ);
	const float Jh = D->RoadWidth * 0.5f + 120.f;
	const FVector2D In = J - Dir * Jh + RightOf(Dir) * Lane, Out = J + Dir2 * Jh + RightOf(Dir2) * Lane;
	const FVector2D Ctrl = C.Turn == 0 ? (In + Out) * 0.5f : J + RightOf(Dir) * Lane + RightOf(Dir2) * Lane;
	C.Pieces.Add(MakePiece(In, Ctrl, Out));
	const FVector2D S1 = Nn - Dir2 * Jh + RightOf(Dir2) * Lane;
	C.Pieces.Add(MakePiece(Out, (Out + S1) * 0.5f, S1));
	C.FromI = C.ToI; C.FromJ = C.ToJ; C.ToI = NI; C.ToJ = NJ;
	// the turn at the end of the new street: straight twice as likely as left or right, never back
	TArray<int32> Opt;
	for (int32 Tn = -1; Tn <= 1; ++Tn)
	{
		const FVector2D D3 = Tn == 0 ? Dir2 : (Tn > 0 ? RightOf(Dir2) : -RightOf(Dir2));
		if (Valid(NI + int32(D3.X), NJ + int32(D3.Y))) { Opt.Add(Tn); if (Tn == 0) Opt.Add(Tn); }
	}
	C.Turn = Opt.Num() ? Opt[R.RandRange(0, Opt.Num() - 1)] : 0;
}

FVector2D AWorldTown::Corner(int32 I, int32 J, int32 Sx, int32 Sy) const
{
	const float Off = D->RoadWidth * 0.5f + D->PavementWidth * 0.55f;
	return Node(I, J) + FVector2D(Sx * Off, Sy * Off);
}

void AWorldTown::NextCorner(FWalker& Wk)
{
	// along the X-road, along the Y-road, or across one of them
	struct FO { int32 I, J, Sx, Sy, W; };
	TArray<FO> Opt;
	if (Valid(Wk.I + Wk.Sx, Wk.J)) Opt.Add({ Wk.I + Wk.Sx, Wk.J, -Wk.Sx, Wk.Sy, 3 });
	if (Valid(Wk.I, Wk.J + Wk.Sy)) Opt.Add({ Wk.I, Wk.J + Wk.Sy, Wk.Sx, -Wk.Sy, 3 });
	Opt.Add({ Wk.I, Wk.J, -Wk.Sx, Wk.Sy, 1 });
	Opt.Add({ Wk.I, Wk.J, Wk.Sx, -Wk.Sy, 1 });
	int32 Sum = 0;
	for (const FO& O : Opt) Sum += O.W;
	int32 Pick = R.RandRange(0, Sum - 1);
	for (const FO& O : Opt)
	{
		if (Pick < O.W) { Wk.I = O.I; Wk.J = O.J; Wk.Sx = O.Sx; Wk.Sy = O.Sy; break; }
		Pick -= O.W;
	}
	FVector2D G = Corner(Wk.I, Wk.J, Wk.Sx, Wk.Sy);
	// keep to the right half of the pavement so people meeting pass each other
	if (Wk.Actor.IsValid())
	{
		const FVector2D From(Wk.Actor->GetActorLocation());
		G += RightOf((G - From).GetSafeNormal()) * 30.f;
		Wk.LastDist = FVector2D::Distance(From, G);
	}
	Wk.Goal = G;
	Wk.Stuck = 0.f;
}

void AWorldTown::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!D.IsValid() || Dt <= 0.f) return;
	// v2.9 level of detail: things far from the camera tick less often, far engines are silent
	LodT -= Dt;
	if (LodT <= 0.f)
	{
		LodT = 0.5f;
		FVector Eye = FVector::ZeroVector;
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			FRotator Rr; PC->GetPlayerViewPoint(Eye, Rr);
			if (const AWorldCameraPawn* Cp = Cast<AWorldCameraPawn>(PC->GetPawn())) Eye = Cp->Focus;   // what the camera looks at
		}
		for (FWalker& Wk : Walkers)
			if (AWorldPerson* P = Wk.Actor.Get()) P->SetActorTickInterval(FVector::Dist2D(P->GetActorLocation(), Eye) > 12000.f ? 0.15f : 0.f);
		for (FCar& C : Cars)
			if (AWorldCar* A = C.Actor.Get())
			{
				const float Dd = FVector::Dist2D(A->GetActorLocation(), Eye);
				A->SetActorTickInterval(Dd > 9000.f ? 0.25f : 0.f);
				A->SetEngineAudible(Dd < 6000.f);
			}
	}
	Dt = FMath::Min(Dt, 0.05f);
	TickCars(Dt);
	TickWalkers(Dt);
	// test runs: how the traffic flows
	static double NextLog = 5.0;
	if (GetWorld()->GetRealTimeSeconds() > NextLog && FCString::Strifind(FCommandLine::Get(), TEXT("-world_shot=")))
	{
		NextLog += 5.0;
		int32 Stopped = 0, Ghosts = 0; float Sum = 0.f;
		for (const FCar& C : Cars) { Stopped += C.Speed < 20.f; Ghosts += C.Ghost > 0.f; Sum += C.Speed; }
		int32 Idle = 0;
		for (const FWalker& Wk : Walkers) Idle += Wk.Stuck > 1.f;
		UE_LOG(LogTemp, Log, TEXT("WORLDTOWN t=%.0f cars stopped %d ghost %d mean %.0f km/h, walkers stuck %d"), GetWorld()->GetRealTimeSeconds(), Stopped, Ghosts, Cars.Num() ? Sum / Cars.Num() * 0.036f : 0.f, Idle);
	}
}

void AWorldTown::TickCars(float Dt)
{
	// things cars stop for: all cars (traffic and the player's), people who are not inside a car
	TArray<FVector2D> CarsAt, PeopleAt;
	FVector2D PlayerAt(1e9f, 1e9f);
	for (TActorIterator<AWorldCar> It(GetWorld()); It; ++It)
	{
		if (It->bKinematic) CarsAt.Add(FVector2D(It->GetActorLocation()));
		else PlayerAt = FVector2D(It->GetActorLocation());
	}
	for (TActorIterator<AWorldPerson> It(GetWorld()); It; ++It) if (!It->IsInCar()) PeopleAt.Add(FVector2D(It->GetActorLocation()));

	for (FCar& C : Cars)
	{
		AWorldCar* A = C.Actor.Get();
		if (!A || C.Pieces.Num() == 0) continue;
		const bool bJunction = C.Pieces.Num() == 2;   // [junction, street] while going through a junction
		C.bInJunction = bJunction;
		const float Left = (1.f - C.T) * C.Pieces[0].Len;

		// how fast it wants to go: slow in turns and before one
		float Want = Cruise;
		if (bJunction) Want = FVector2D::DotProduct((C.Pieces[0].P2 - C.Pieces[0].P1).GetSafeNormal(), (C.Pieces[0].P1 - C.Pieces[0].P0).GetSafeNormal()) > 0.9f ? Cruise * 0.8f : TurnSpeed;
		if (!bJunction && C.Turn != 0 && Left < 1600.f) Want = FMath::Lerp(TurnSpeed, Cruise, Left / 1600.f);

		// v2.8 rammed by the player: stands with hazard lights for a while
		C.HonkCool -= Dt;
		if (A->Rammed > 0.f)
		{
			A->Rammed -= Dt;
			Want = 0.f;
			if (A->GetIndicator() != 2) A->SetIndicator(2);
			if (A->Rammed <= 0.f) A->SetIndicator(0);
		}
		// something in front: slow down, stop 6 m before it (cars) / 4 m (people)
		if (C.Ghost <= 0.f)
		{
			auto Check = [&](const FVector2D& O, float LatMax, float Keep)
			{
				const FVector2D Rel = O - C.Pos;
				const float Along = FVector2D::DotProduct(Rel, C.Dir);
				if (Along < 50.f || Along > 1600.f) return;
				if (FMath::Abs(FVector2D::CrossProduct(C.Dir, Rel)) > LatMax) return;
				Want = FMath::Min(Want, FMath::Max(0.f, (Along - Keep) * 1.3f));
			};
			for (const FVector2D& O : CarsAt) if (FVector2D::DistSquared(O, C.Pos) > 100.f) Check(O, 240.f, 620.f);
			// v2.8 the player's car: same rule, but this one is honked at when it blocks the way
			const float Before = Want;
			Check(PlayerAt, 260.f, 620.f);
			const bool bByPlayer = Want < Before - 1.f && Want < 30.f;
			C.PlayerBlock = bByPlayer ? C.PlayerBlock + Dt : 0.f;
			if (C.PlayerBlock > 1.5f && C.HonkCool <= 0.f) { A->Honk(0.45f); C.HonkCool = 4.f + R.FRandRange(0.f, 2.f); }
			for (const FVector2D& O : PeopleAt) Check(O, 300.f, 420.f);
		}
		else
		{
			C.Ghost -= Dt;
			// v2.9 even while pushing through a jam it never drives through the player's car
			const FVector2D Rel = PlayerAt - C.Pos;
			const float Al = FVector2D::DotProduct(Rel, C.Dir);
			if (Al > 50.f && Al < 1600.f && FMath::Abs(FVector2D::CrossProduct(C.Dir, Rel)) < 260.f) Want = FMath::Min(Want, FMath::Max(0.f, (Al - 620.f) * 1.3f));
		}

		const bool bBrake = Want < C.Speed - 40.f;
		C.Speed = FMath::FInterpConstantTo(C.Speed, Want, Dt, bBrake ? 1100.f : 320.f);
		// waiting too long (everyone waits for everyone at a junction): drive on through for a moment
		C.Wait = C.Speed < 20.f ? C.Wait + Dt : 0.f;
		if (C.Wait > 5.f + (&C - Cars.GetData()) * 0.4f && C.PlayerBlock <= 0.f && A->Rammed <= 0.f) { C.Ghost = 2.5f; C.Wait = 0.f; }

		// move along the curves
		float Step = C.Speed * Dt;
		while (Step > 0.f && C.Pieces.Num() > 0)
		{
			const float Rem = (1.f - C.T) * C.Pieces[0].Len;
			if (Step < Rem) { C.T += Step / C.Pieces[0].Len; Step = 0.f; break; }
			Step -= Rem;
			C.Pieces.RemoveAt(0);
			C.T = 0.f;
			if (C.Pieces.Num() == 0) PlanNext(C);
		}
		const FPiece& P = C.Pieces[0];
		C.Pos = Bez(P, C.T);
		const FVector2D Tan = (P.P1 - P.P0) * (2.f * (1.f - C.T)) + (P.P2 - P.P1) * (2.f * C.T);
		if (!Tan.IsNearlyZero()) C.Dir = Tan.GetSafeNormal();

		// on the road: height and pitch from the road under the front and back wheels
		const float Zf = D->SurfaceZ(C.Pos + C.Dir * 135.f), Zb = D->SurfaceZ(C.Pos - C.Dir * 135.f);
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Zf - Zb, 270.f));
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(C.Dir.Y, C.Dir.X));
		// front wheels follow the curve: bend of the path ahead
		float Steer = 0.f;
		if (P.Len > 1.f)
		{
			const FVector2D A2 = (P.P2 - P.P1) - (P.P1 - P.P0);   // half the second derivative
			const float Curv = FVector2D::CrossProduct(Tan, A2 * 2.f) / FMath::Max(1.f, FMath::Pow(Tan.Size(), 3.f));
			Steer = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(270.f * Curv)), -34.f, 34.f);
		}
		A->DriveKinematic(FVector(C.Pos, (Zf + Zb) * 0.5f + AWorldCar::RestBoxZ), FRotator(Pitch, Yaw, 0.f), C.Speed, Steer, bBrake || C.Speed < 5.f, Dt);
		// blink before a turn and through it
		const int32 Ind = (!bJunction && C.Turn != 0 && Left < 2600.f) ? C.Turn : 0;
		const int32 IndNow = bJunction ? A->GetIndicator() : Ind;
		if (A->Rammed <= 0.f && A->GetIndicator() != IndNow) A->SetIndicator(IndNow);
	}
}

void AWorldTown::TickWalkers(float Dt)
{
	// v2.8 the player's car: people jump out of its way, and step aside when it honks behind them
	const AWorldCar* Pc = nullptr;
	for (TActorIterator<AWorldCar> It(GetWorld()); It; ++It) if (!It->bKinematic) { Pc = *It; break; }
	const FVector2D PcAt = Pc ? FVector2D(Pc->GetActorLocation()) : FVector2D(1e9f, 1e9f);
	const FVector2D PcVel = Pc ? FVector2D(Pc->GetVelocity()) : FVector2D::ZeroVector;
	const float PcSpeed = PcVel.Size();
	const FVector2D PcDir = PcSpeed > 1.f ? PcVel / PcSpeed : (Pc ? FVector2D(Pc->GetActorForwardVector()) : FVector2D(1, 0));
	const bool bHorn = Pc && Pc->GetHorn();
	for (FWalker& Wk : Walkers)
	{
		AWorldPerson* P = Wk.Actor.Get();
		if (!P) continue;
		const FVector2D At(P->GetActorLocation());
		static const bool bNoDodge = FParse::Param(FCommandLine::Get(), TEXT("world_nododge"));   // test: walkers never jump aside
		if (Pc && !bNoDodge && !P->IsBusy() && FVector2D::DistSquared(At, PcAt) < 2500.f * 2500.f)
		{
			const FVector2D Rel = At - PcAt;
			const float Along = FVector2D::DotProduct(Rel, PcDir), Side = FVector2D::CrossProduct(PcDir, Rel);
			const FVector2D Away = FVector2D(-PcDir.Y, PcDir.X) * (Side >= 0.f ? 1.f : -1.f);
			// coming at them: less than ~1.4 s away and within the car's width (+ a step): jump aside (90% manage)
			if (PcSpeed > 280.f && Along > 0.f && Along < PcSpeed * 1.4f + 250.f && FMath::Abs(Side) < 230.f && R.FRand() < 0.9f) P->Dodge(Away, 0.9f);
			// the horn: anyone ahead within 20 m steps off its line
			else if (bHorn && Along > 0.f && Along < 2000.f && FMath::Abs(Side) < 400.f) P->Dodge(Away, 1.3f);
		}
		if (P->IsBusy()) { Wk.Stuck = 0.f; continue; }
		const float Dist = FVector2D::Distance(At, Wk.Goal);
		if (Dist < 60.f) { NextCorner(Wk); continue; }
		P->SetDirectInput((Wk.Goal - At).GetSafeNormal(), false);
		// not getting closer for 3 s (a lamp post, a parked car): try another way
		const float Ti = P->GetActorTickInterval();   // v2.9 far walkers move in steps: judge progress over their own tick
		Wk.Stuck = Dist > Wk.LastDist - 40.f * FMath::Max(Dt, Ti) - (Ti > 0.f ? 300.f * Ti : 0.f) ? Wk.Stuck + Dt : FMath::Max(0.f, Wk.Stuck - Dt);
		if (Ti > 0.f) Wk.Stuck = FMath::Min(Wk.Stuck, 1.f);   // far: never re-routed for being slow
		Wk.LastDist = FMath::Min(Wk.LastDist, Dist);
		if (Wk.Stuck > 3.f) NextCorner(Wk);
	}
}
