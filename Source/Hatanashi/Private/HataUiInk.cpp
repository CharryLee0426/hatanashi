#include "HataUiInk.h"
#include "Algo/BinarySearch.h"
#include "Engine/Texture2D.h"
#include "RHITypes.h"

namespace HataUi
{
namespace
{
	// The brush: a round belly, and a tip that lies towards the upper left, where the hand of somebody who writes with his right leaves it.
	constexpr float TipLong = 1.50f, TipBlunt = 0.13f;           // in radii of the belly: how far away the tip is, and how thick
	constexpr float Never = -1.0e6f;
	constexpr float Thread = 0.62f * 768.0f / 128.0f;            // of the sash, in texels at 768: HataUiWriting.cpp lays the cloth so, and its picture has 128 threads (build_art.py)
	constexpr float Slant = UE_INV_SQRT_2;

	// Noise that repeats after 256 texels: three layers of a lattice whose cells are so many texels wide.
	constexpr int32 NoiseSide = 256;
	uint32 InkHash(int32 X, int32 Y, uint32 Salt)
	{
		uint32 H = static_cast<uint32>(X) * 0x8DA6B343u ^ static_cast<uint32>(Y) * 0xD8163841u ^ Salt * 0xCB1AB31Fu;
		H = (H ^ (H >> 13)) * 0x5BD1E995u;
		return H ^ (H >> 15);
	}
	TArray<float> InkNoise(int32 CellX, int32 CellY, uint32 Salt)
	{
		TArray<float> Out;
		Out.SetNumZeroed(NoiseSide * NoiseSide);
		float Weight = 0.55f;
		for (int32 Layer = 0; Layer < 3; ++Layer, Weight *= 0.55f)
		{
			const int32 Cx = FMath::Max(1, CellX >> Layer), Cy = FMath::Max(1, CellY >> Layer), Nx = NoiseSide / Cx, Ny = NoiseSide / Cy;
			const auto At = [&](int32 X, int32 Y) { return static_cast<float>(InkHash(X % Nx, Y % Ny, Salt + Layer) & 0xFFFF) / 65535.0f; };
			for (int32 Y = 0; Y < NoiseSide; ++Y)
			{
				for (int32 X = 0; X < NoiseSide; ++X)
				{
					const int32 Ix = X / Cx, Iy = Y / Cy;
					const float Fx = FMath::SmoothStep(0.0f, 1.0f, static_cast<float>(X % Cx) / Cx), Fy = FMath::SmoothStep(0.0f, 1.0f, static_cast<float>(Y % Cy) / Cy);
					Out[Y * NoiseSide + X] += Weight * FMath::Lerp(FMath::Lerp(At(Ix, Iy), At(Ix + 1, Iy), Fx), FMath::Lerp(At(Ix, Iy + 1), At(Ix + 1, Iy + 1), Fx), Fy);
				}
			}
		}
		for (float& V : Out) { V = FMath::Clamp(V * 0.95f, 0.0f, 1.0f); }      // the three weights add up to 1.05
		return Out;
	}
	struct FInkGround { TArray<float> Fibre, Grain, Hairs; };
	const FInkGround& InkGround()
	{
		// Hairs: across the brush along Y, along the stroke along X.
		static const FInkGround Known = {InkNoise(8, 8, 11), InkNoise(64, 64, 23), InkNoise(128, 8, 37)};
		return Known;
	}
	float InkSample(const TArray<float>& Noise, int32 X, int32 Y) { return Noise[(Y & (NoiseSide - 1)) * NoiseSide + (X & (NoiseSide - 1))]; }
	float InkSmooth(float From, float To, float V) { const float T = FMath::Clamp((V - From) / (To - From), 0.0f, 1.0f); return T * T * (3.0f - 2.0f * T); }

	// Distance to the brush, negative inside; Dx, Dy from the middle of its belly.
	float InkAway(float Dx, float Dy, float Radius)
	{
		constexpr float Bend = (1.0f - TipBlunt) / TipLong;
		static const float Lean = FMath::Sqrt(1.0f - Bend * Bend);
		const float V = -(Dx + Dy) * Slant, U = FMath::Abs(Dx - Dy) * Slant, K = Lean * V - Bend * U, Long = TipLong * Radius;
		return K < 0.0f ? FMath::Sqrt(U * U + V * V) - Radius : K > Lean * Long ? FMath::Sqrt(U * U + (V - Long) * (V - Long)) - Radius * TipBlunt : U * Lean + V * Bend - Radius;
	}
}

FHataInk::FHataInk(const hata::StrokeChar& What, int32 Texels, EHataGround InGround, int32 InSeed)
	: Side(FMath::DivideAndRoundUp(Texels, Tile) * Tile), Ground(InGround), Seed(InSeed), Fine(Side / 768.0f)
{
	const float Step = 2.0f / Side;
	for (const std::vector<hata::InkPoint>& Points : What.strokes)
	{
		TArray<FSample>& Way = Ways.AddDefaulted_GetRef();
		const int32 Count = static_cast<int32>(Points.size());
		const auto At = [&](int32 I)
		{
			const auto Point = [&](int32 P) { return FVector2f(Points[P].at.x, Points[P].at.y); };
			return I < 0 ? Point(0) * 2.0f - Point(1) : I >= Count ? Point(Count - 1) * 2.0f - Point(Count - 2) : Point(I);
		};
		float Whole = 0.0f, Run = 0.0f;
		for (int32 I = 1; I < Count; ++I) { Whole += (At(I) - At(I - 1)).Size(); }
		for (int32 I = 0; I + 1 < Count; ++I)
		{
			// The way of the brush is a curve through the points. The hand counts the straight lines between them, so each keeps its share.
			const FVector2f A = At(I - 1), B = At(I), C = At(I + 1), D = At(I + 2);
			const float Long = (C - B).Size();
			const int32 Parts = FMath::Max(1, FMath::CeilToInt32(Long / Step));
			for (int32 K = 0; K < Parts + (I + 2 == Count); ++K)
			{
				const float U = static_cast<float>(K) / Parts;
				const FVector2f Place = (B * 2.0f + (C - A) * U + (A * 2.0f - B * 5.0f + C * 4.0f - D) * U * U + (B * 3.0f - A - C * 3.0f + D) * U * U * U) * 0.5f;
				const FVector2f Along = (C - A) + (A * 2.0f - B * 5.0f + C * 4.0f - D) * 2.0f * U + (B * 3.0f - A - C * 3.0f + D) * 3.0f * U * U;
				Way.Add({Place, Along.GetSafeNormal(), FMath::Lerp(Points[I].width, Points[I + 1].width, U), (Run + Long * U) / FMath::Max(Whole, 1e-4f), Run + Long * U});
			}
			Run += Long;
		}
		float Broad = 1e-3f;                                       // the brush where he presses most
		for (const FSample& One : Way) { Broad = FMath::Max(Broad, One.Width); }
		// Where the way turns within the breadth of the brush, it is rubbed round on the spot: no hair stays dry there. They close before he gets
		// there, and part again only a good way behind it, so that a hook is one piece with its turn.
		for (int32 I = 0; I < Way.Num(); ++I)
		{
			const int32 Reach = FMath::Max(2, FMath::RoundToInt32(Way[I].Width * 0.45f / Step));
			const float Turn = 1.0f - FVector2f::DotProduct(Way[FMath::Max(0, I - Reach)].Way, Way[FMath::Min(Way.Num() - 1, I + Reach)].Way);
			Way[I].Hairs = 1.0f - InkSmooth(0.10f, 0.55f, Turn);
		}
		for (int32 I = 1; I < Way.Num(); ++I) { Way[I].Hairs = FMath::Min(Way[I].Hairs, Way[I - 1].Hairs + (Way[I].Run - Way[I - 1].Run) / (3.5f * Broad)); }
		for (int32 I = Way.Num() - 2; I >= 0; --I) { Way[I].Hairs = FMath::Min(Way[I].Hairs, Way[I + 1].Hairs + (Way[I + 1].Run - Way[I].Run) / (1.8f * Broad)); }
		// A press that closes the stroke squeezes out what the belly still holds: the end is the wettest place of all. One that runs out has none.
		const float Last = Way.IsEmpty() ? 0.0f : Way.Last().Width;
		for (FSample& One : Way) { One.Hairs *= Last > Broad * 0.55f ? InkSmooth(0.50f * Last, 1.90f * Last, Whole - One.Run) : 1.0f; }
		// The last stroke on the sash is written with what is left in the brush, and there is hardly anything.
		if (Ground == EHataGround::Cloth && Ways.Num() == static_cast<int32>(What.strokes.size()))
		{
			for (FSample& One : Way) { One.Spent = 0.95f * InkSmooth(0.0f, 0.75f, One.Share); }
		}
	}
	Next.SetNumZeroed(Ways.Num());

	// What is still to be written is the same brush without any ink.
	Deep.Init(-9.0f, Side * Side);
	Born.Init(Never, Side * Side);
	Bare.Init(0.0f, Side * Side);
	Touched.Init(false, FMath::Square(Side / Tile));
	Fresh.Init(Never, Touched.Num());
	for (int32 S = 0; S < Ways.Num(); ++S)
	{
		for (int32 I = 0; I < Ways[S].Num(); I += FMath::Clamp(FMath::FloorToInt32(Ways[S][I].Width * Side / 18.0f), 1, 3)) { Stamp(Ways[S][I], S, 0.0f); }
	}
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(Side * Side);
	for (int32 I = 0; I < Pixels.Num(); ++I) { Pixels[I] = FColor(255, 255, 255, static_cast<uint8>(255.0f * FMath::Clamp(0.5f + Deep[I] / 3.0f, 0.0f, 1.0f))); }
	Lay(ShapeTexture, Shape, Pixels, Side);
	Deep.Init(-9.0f, Side * Side);
	Born.Init(Never, Side * Side);
	Bare.Init(0.0f, Side * Side);
	Touched.Init(false, Touched.Num());
	Fresh.Init(Never, Fresh.Num());
	Pixels.Init(FColor(24, 20, 18, 0), Side * Side);             // ink that is not there, so that no light seam lies around the rest
	Lay(InkTexture, Ink, Pixels, Side);
}

void FHataInk::Lay(TStrongObjectPtr<UTexture2D>& Texture, FSlateBrush& Brush, const TArray<FColor>& Pixels, int32 Size)
{
	UTexture2D* Made = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
	Texture.Reset(Made);
	if (!Made)
	{
		return;
	}
	Made->SRGB = true;
	Made->NeverStream = true;
	Made->Filter = TF_Bilinear;
	Made->LODGroup = TEXTUREGROUP_UI;
	Made->AddressX = Made->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Mip.BulkData.Unlock();
	Made->UpdateResource();
	Brush.SetResourceObject(Made);
	Brush.ImageSize = FVector2f(Size, Size);
	Brush.DrawAs = ESlateBrushDrawType::Image;
}

FHataInk::FTip FHataInk::TipAt(int32 Stroke, float Share) const
{
	if (!Ways.IsValidIndex(Stroke) || Ways[Stroke].IsEmpty())
	{
		return {};
	}
	const TArray<FSample>& Way = Ways[Stroke];
	const int32 After = Algo::LowerBoundBy(Way, Share, &FSample::Share);
	if (After <= 0 || After >= Way.Num())
	{
		const FSample& Edge = After <= 0 ? Way[0] : Way.Last();
		return {Edge.At, Edge.Width};
	}
	const FSample &A = Way[After - 1], &B = Way[After];
	const float Part = B.Share > A.Share ? (Share - A.Share) / (B.Share - A.Share) : 1.0f;
	return {FMath::Lerp(A.At, B.At, Part), FMath::Lerp(A.Width, B.Width, Part)};
}

void FHataInk::Pull(int32 Stroke, float Share, float Now, const FVector2f& Shake, float Swell)
{
	if (!Ways.IsValidIndex(Stroke))
	{
		return;
	}
	const TArray<FSample>& Way = Ways[Stroke];
	int32& First = Next[Stroke];
	int32 Last = First;
	while (Last < Way.Num() && Way[Last].Share <= Share) { ++Last; }
	// The hand has moved on from where it shook to a picture ago, without a step.
	const FVector2f Before = First == 0 ? Shake : Shook;
	for (const int32 From = First; First < Last; ++First)
	{
		FSample Here = Way[First];
		Here.At += FMath::Lerp(Before, Shake, FMath::SmoothStep(0.0f, 1.0f, static_cast<float>(First - From + 1) / (Last - From)));
		Stamp(Here, Stroke, Now);
	}
	Shook = Shake;
	if (Swell > 1.0f && First > 0)
	{
		FSample Here = Way[First - 1];
		Here.At += Shake;
		Here.Width *= Swell;
		Stamp(Here, Stroke, Now);
	}
}

void FHataInk::Stamp(const FSample& Where, int32 Stroke, float Now)
{
	const TArray<float>& Hairs = InkGround().Hairs;
	const bool bCloth = Ground == EHataGround::Cloth;
	const float Radius = Where.Width * 0.5f * Side, Cx = Where.At.X * Side - 0.5f, Cy = Where.At.Y * Side - 0.5f, Past = bCloth ? 8.0f : 4.0f;      // as far as the ink creeps
	const float Up = Radius * (TipLong * Slant + TipBlunt), Before = FMath::Max(Radius, Up) + Past;
	const int32 X0 = FMath::Max(0, FMath::FloorToInt32(Cx - Before)), X1 = FMath::Min(Side - 1, FMath::CeilToInt32(Cx + Radius + Past));
	const int32 Y0 = FMath::Max(0, FMath::FloorToInt32(Cy - Before)), Y1 = FMath::Min(Side - 1, FMath::CeilToInt32(Cy + Radius + Past));
	// The brush has less and less to give: after a quarter of the side the first hairs part.
	const float Thirst = FMath::Max(Where.Spent, FMath::Clamp((Where.Run - (bCloth ? 0.16f : 0.24f)) / 0.72f, 0.0f, 1.0f));
	const int32 Along = FMath::FloorToInt32(Where.Run * 330.0f) + Stroke * 71 + Seed * 37, Across = Stroke * 53 + Seed * 19;
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			const float Dx = X - Cx, Dy = Y - Cy, In = -InkAway(Dx, Dy, Radius);
			const int32 I = Y * Side + X;
			float& Was = Deep[I];
			if (In <= -Past || (In <= Was && In < -1.0f))
			{
				continue;
			}
			if (In > -1.0f)
			{
				float Left = 0.0f;
				if (Thirst > 0.0f)
				{
					const float Hair = (Dy * Where.Way.X - Dx * Where.Way.Y) / FMath::Max(Radius, 1.0f);
					Left = Thirst * Where.Hairs * InkSmooth(0.56f, 0.34f, InkSample(Hairs, Along, FMath::FloorToInt32(Hair * 74.0f) + Across));
				}
				// Where ink stands already, more of it only fills what was left free.
				Bare[I] = Was > 0.0f ? FMath::Min(Bare[I], Left) : Left;
				Born[I] = Now;
				float& Newest = Fresh[(Y / Tile) * (Side / Tile) + X / Tile];
				Newest = FMath::Max(Newest, Now);
			}
			else if (bCloth)
			{
				Bare[I] = 0.7f * Thirst * Where.Hairs;            // beside the brush: a dry one has little to give to the threads
			}
			Was = FMath::Max(Was, In);
			Touched[(Y / Tile) * (Side / Tile) + X / Tile] = true;
		}
	}
}

FColor FHataInk::Colour(int32 X, int32 Y, float Now) const
{
	const int32 I = Y * Side + X;
	const float In = Deep[I] / Fine;
	const bool bCloth = Ground == EHataGround::Cloth;
	if (In <= (bCloth ? -7.0f : -4.0f))
	{
		return FColor(24, 20, 18, 0);
	}
	const FInkGround& G = InkGround();
	const float Age = FMath::Max(0.0f, Now - (Born[I] > Never ? Born[I] : Now)), Wet = FMath::Exp(-FMath::Square(Age / 1.9f));
	// Along which threads it creeps. On cloth they cross, and it goes farther.
	const int32 Nx = FMath::FloorToInt32(X / Fine) + Seed * 61, Ny = FMath::FloorToInt32(Y / Fine) + Seed * 97;
	float Creep, Weave = 1.0f;
	if (bCloth)
	{
		// Each thread drinks for itself: some carry the ink a good way out, the one beside it hardly any. Between them the cloth shows through.
		const float U = X / Fine / Thread, V = Y / Fine / Thread;
		const int32 Warp = FMath::FloorToInt32(U), Weft = FMath::FloorToInt32(V);
		const float Along = InkSample(G.Fibre, Nx / 13, Weft * 37 + Seed), Down = InkSample(G.Fibre, Warp * 41 + 80, Ny / 13);
		Creep = (0.6f + 5.6f * InkSmooth(0.44f, 0.80f, FMath::Max(Along, Down))) * (1.0f - Bare[I]);
		const bool bOver = ((Warp + Weft) & 1) != 0;
		const float Crown = FMath::Abs(FMath::Sin((bOver ? U : V) * UE_PI));
		Weave = 0.80f + 0.16f * Crown + 0.08f * (bOver ? Down : Along);
	}
	else
	{
		Creep = 2.7f * FMath::Clamp((InkSample(G.Fibre, Nx, Ny) - 0.36f) * 2.6f, 0.0f, 1.2f);
	}
	const float Edge = In + Creep * (1.0f - FMath::Exp(-Age / (bCloth ? 1.3f : 0.8f))) - 0.6f;
	const float Cover = FMath::Clamp(0.5f + Edge * Fine / 1.3f, 0.0f, 1.0f);
	if (Cover <= 0.0f)
	{
		return FColor(24, 20, 18, 0);
	}
	const float Grain = InkSample(G.Grain, Nx * 3, Ny * 3) - 0.5f;
	const float Dull = 0.120f + Grain * 0.085f - 0.045f * FMath::Exp(-FMath::Max(In, 0.0f) / 2.6f);
	// Wet ink stands on the paper with a round edge. The side towards the lamp shines. Cloth drinks it at once and is only damp.
	float Shine = 0.0f;
	if (Wet > 0.02f && In > 0.5f)
	{
		const int32 R = FMath::Max(2, FMath::RoundToInt32(3.0f * Fine));
		const float Gx = Deep[Y * Side + FMath::Min(X + R, Side - 1)] - Deep[Y * Side + FMath::Max(X - R, 0)], Gy = Deep[FMath::Min(Y + R, Side - 1) * Side + X] - Deep[FMath::Max(Y - R, 0) * Side + X];
		const float Steep = FMath::Sqrt(Gx * Gx + Gy * Gy), Facing = Steep > 0.05f ? (Gx + Gy) / Steep * Slant : 0.0f;
		const float Rim = InkSmooth(0.8f, 3.2f, In) * InkSmooth(8.0f, 4.0f, In) * FMath::Min(1.0f, Steep / (R * 1.2f));
		Shine = Wet * (bCloth ? 0.16f : 1.0f) * (1.0f - 0.8f * Bare[I]) * (Rim * (0.40f * FMath::Square(FMath::Max(Facing, 0.0f)) + 0.07f * FMath::Max(-Facing, 0.0f)) + 0.035f * InkSmooth(4.0f, 13.0f, In) * (1.0f + 3.0f * Grain));
	}
	const float Black = FMath::Lerp(Dull, 0.030f, Wet);
	const auto Byte = [](float V) { return static_cast<uint8>(FMath::Clamp(V, 0.0f, 1.0f) * 255.0f + 0.5f); };
	const float Alpha = Cover * (1.0f - Bare[I] * FMath::Lerp(0.86f, 0.62f, Wet)) * (bCloth ? Weave * FMath::Lerp(0.92f, 0.98f, Wet) : FMath::Lerp(0.955f, 1.0f, Wet));
	return FColor(Byte(Black * 1.04f + Shine * (bCloth ? 0.74f : 1.0f)), Byte(Black * 0.92f + Shine * (bCloth ? 0.84f : 0.83f)), Byte(Black * 0.84f + Shine * (bCloth ? 1.0f : 0.58f)), Byte(Alpha));
}

void FHataInk::Dry(float Now)
{
	const int32 Row = Side / Tile;
	TArray<int32> Due;
	++Frame;
	for (int32 T = 0; T < Touched.Num(); ++T)
	{
		// What the brush touches changes at once; what only dries is looked at in turn, eight times a second and more.
		const float Age = Now - Fresh[T];
		if (Touched[T] || (Age < DrySeconds + 0.3f && (T + T / Row + Frame) % 6 == 0)) { Due.Add(T); }
		Touched[T] = false;
	}
	Sent = Due.Num() * Tile * Tile;
	UTexture2D* Texture = InkTexture.Get();
	if (Due.IsEmpty() || !Texture || !Texture->GetResource())
	{
		return;
	}
	FColor* const Pixels = new FColor[Sent];
	FUpdateTextureRegion2D* const Regions = new FUpdateTextureRegion2D[Due.Num()];
	for (int32 D = 0; D < Due.Num(); ++D)
	{
		const int32 X0 = Due[D] % Row * Tile, Y0 = Due[D] / Row * Tile;
		for (int32 Y = 0; Y < Tile; ++Y)
		{
			for (int32 X = 0; X < Tile; ++X) { Pixels[(D * Tile + Y) * Tile + X] = Colour(X0 + X, Y0 + Y, Now); }
		}
		Regions[D] = FUpdateTextureRegion2D(X0, Y0, 0, D * Tile, Tile, Tile);
	}
	Texture->UpdateTextureRegions(0, Due.Num(), Regions, Tile * sizeof(FColor), sizeof(FColor), reinterpret_cast<uint8*>(Pixels), [](uint8* Data, const FUpdateTextureRegion2D* Where)
	{
		delete[] reinterpret_cast<FColor*>(Data);
		delete[] Where;
	});
}
}
