#include "HataBodies.h"
#include "HataData.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Hata/Run.h"

namespace
{
	struct FBodyTable
	{
		TArray<FHataBody> Bodies, Heroes;
		TMap<FString, FString> Bases, Strikes, Props;
		TArray<FHataThing> Things;
	};

	FString BodyText(const hata::JsonValue& Json, const char* Key) { return HataUnits::ToText(Json.Str(Key, "")); }

	double BodyNumber(const hata::JsonValue& Json, const char* Key, size_t Which, double Otherwise)
	{
		const hata::JsonValue* List = Json.Find(Key);
		return List && Which < List->array.size() ? List->array[Which].number : Otherwise;
	}

	// "at" in metres, "turn" in degrees (up, round, over), "size" as a share or three of them.
	FTransform PlaceOf(const hata::JsonValue& Json)
	{
		const FVector At(BodyNumber(Json, "at", 0, 0.0), BodyNumber(Json, "at", 1, 0.0), BodyNumber(Json, "at", 2, 0.0));
		const FRotator Turn(BodyNumber(Json, "turn", 0, 0.0), BodyNumber(Json, "turn", 1, 0.0), BodyNumber(Json, "turn", 2, 0.0));
		return FTransform(Turn, At * HataUnits::CmPerMetre, FVector(BodyNumber(Json, "size", 0, 1.0), BodyNumber(Json, "size", 1, 1.0), BodyNumber(Json, "size", 2, 1.0)));
	}

	FHataBody ReadBody(const hata::JsonValue& Json)
	{
		FHataBody Body;
		Body.Id = BodyText(Json, "id");
		Body.Style = BodyText(Json, "style");
		Body.Mesh = BodyText(Json, "mesh");
		Body.Scale = static_cast<float>(Json.Num("scale", 1.0));
		Body.Pose = BodyText(Json, "pose");
		Body.Mask = BodyText(Json, "mask");
		Body.BrokenMask = BodyText(Json, "brokenMask");
		Body.InsteadOf = BodyText(Json, "insteadOf");
		Body.bMirror = Json.Bool("mirror", false);
		for (const std::string& Room : Json.StrList("inRooms")) { Body.InRooms.Add(HataUnits::ToText(Room)); }
		for (const std::string& Name : Json.StrList("names")) { Body.Names.Add(HataUnits::ToText(Name)); }
		for (const std::string& Piece : Json.StrList("wear")) { Body.Wear.Add(HataUnits::ToText(Piece)); }
		const auto Pairs = [&Json](const char* Key, TMap<FString, FString>& Into)
		{
			if (const hata::JsonValue* List = Json.Find(Key))
			{
				for (const auto& [Name, Clip] : List->object) { Into.Add(HataUnits::ToText(Name), HataUnits::ToText(Clip.string)); }
			}
		};
		Pairs("clips", Body.Clips);
		Pairs("states", Body.States);
		Pairs("wearAt", Body.WearAt);
		Pairs("rooms", Body.Rooms);
		Pairs("first", Body.First);
		Pairs("becomes", Body.Becomes);
		Body.Banner = BodyText(Json, "banner");
		Body.BannerDown = BodyText(Json, "bannerDown");
		Body.Unless = Json.Str("unless", "");
		if (const hata::JsonValue* List = Json.Find("sheaths"))
		{
			for (const hata::JsonValue& One : List->array)
			{
				const auto N = [&One](size_t Which) { return Which < One.array.size() ? One.array[Which].number : 0.0; };
				Body.Sheaths.Emplace(FQuat(N(3), N(4), N(5), N(6)).GetNormalized(), FVector(N(0), N(1), N(2)));
			}
		}
		if (const hata::JsonValue* List = Json.Find("carries"))
		{
			for (const hata::JsonValue& One : List->array)
			{
				const FVector Light(BodyNumber(One, "lightAt", 0, 0.0), BodyNumber(One, "lightAt", 1, 0.0), BodyNumber(One, "lightAt", 2, 0.0));
				Body.Carries.Add({BodyText(One, "mesh"), PlaceOf(One), static_cast<float>(One.Num("lumens", 0.0)), Light * HataUnits::CmPerMetre, BodyText(One, "bone"), std::string(One.Str("givenOn", "")), BodyText(One, "cloth")});
			}
		}
		return Body;
	}

	const FBodyTable& BodyTable()
	{
		static const FBodyTable Table = []
		{
			FBodyTable Out;
			const hata::Result Read = HataData::ForEach(TEXT("bodies"), [&Out](const hata::JsonValue& Json)
			{
				const auto Each = [&Json](const char* Key, TFunctionRef<void(const hata::JsonValue&)> Use)
				{
					if (const hata::JsonValue* List = Json.Find(Key)) { for (const hata::JsonValue& Item : List->array) { Use(Item); } }
				};
				Each("bodies", [&](const hata::JsonValue& Item) { Out.Bodies.Add(ReadBody(Item)); });
				Each("heroes", [&](const hata::JsonValue& Item) { Out.Heroes.Add(ReadBody(Item)); });
				Each("things", [&](const hata::JsonValue& Item) { Out.Things.Add({Item.Str("flag", ""), BodyText(Item, "place"), BodyText(Item, "mesh"), BodyText(Item, "material"), PlaceOf(Item)}); });
				Each("styles", [&](const hata::JsonValue& Item)
				{
					Out.Bases.Add(BodyText(Item, "id"), BodyText(Item, "base"));
					Out.Strikes.Add(BodyText(Item, "id"), BodyText(Item, "strike"));
				});
				if (const hata::JsonValue* Props = Json.Find("props"))
				{
					for (const auto& [Wanted, There] : Props->object) { Out.Props.Add(HataUnits::ToText(Wanted), HataUnits::ToText(There.string)); }
				}
				return hata::Result{};
			});
			UE_CLOG(!Read.ok, LogHata, Error, TEXT("Bodies: %s"), *HataUnits::ToText(Read.error));
			if (Out.Heroes.IsEmpty())
			{
				Out.Heroes.Add({TEXT("player"), {}, TEXT("peasant")});
			}
			return Out;
		}();
		return Table;
	}
}

const FHataBody* HataBodies::Find(const FString& IdOrName)
{
	FString Id = IdOrName;
	for (const TCHAR* Prefix : {TEXT("enemy_"), TEXT("boss_"), TEXT("npc_")})
	{
		if (Id.RemoveFromStart(Prefix))
		{
			break;
		}
	}
	return BodyTable().Bodies.FindByPredicate([&Id](const FHataBody& Body) { return Body.Id == Id || Body.Names.Contains(Id); });
}

FString HataBodies::LookIn(const FString& Id, const FString& Room)
{
	const FHataBody* His = Find(Id);
	const FHataBody* There = !His ? nullptr : BodyTable().Bodies.FindByPredicate([His, &Room](const FHataBody& Body) { return Body.InsteadOf == His->Id && Body.InRooms.Contains(Room); });
	return There ? Id.LeftChop(His->Id.Len()) + There->Id : Id;                 // "enemy_archer" becomes "enemy_archer_old": what he is stays in front
}

FString HataBodies::FirstIn(const FString& Look, const FString& Room, const hata::Profile& Profile)
{
	const FHataBody* Row = Find(Look);
	const FString* First = Row && (Row->Unless.empty() || !Profile.HasFlag(Row->Unless)) ? Row->First.Find(Room) : nullptr;
	return First ? TEXT("enemy_") + *First : FString();
}

const FHataBody& HataBodies::Hero(hata::Rank Rank)
{
	const TArray<FHataBody>& Heroes = BodyTable().Heroes;
	return Heroes[FMath::Min(static_cast<int32>(Rank), Heroes.Num() - 1)];
}

FString HataBodies::BaseOf(const FString& Style) { return BodyTable().Bases.FindRef(Style); }

FString HataBodies::StrikeOf(const FString& Style)
{
	const FString Strike = BodyTable().Strikes.FindRef(Style);
	return Strike.IsEmpty() ? FString(TEXT("ashigaru_slash")) : Strike;
}

const TArray<FHataThing>& HataBodies::Things() { return BodyTable().Things; }

FString HataBodies::PropFor(const FString& Mesh) { return BodyTable().Props.FindRef(Mesh); }
