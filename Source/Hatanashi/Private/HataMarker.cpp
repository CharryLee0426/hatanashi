#include "HataMarker.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"

AHataMarker::AHataMarker()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetCanBeDamaged(false);
}

FString AHataMarker::IdText() const { return Id.IsNone() ? FString() : Id.ToString().ToLower(); }

void AHataMarker::PostInitializeComponents()
{
	Super::PostInitializeComponents();
#if WITH_EDITORONLY_DATA
	// The editor keeps every spelling, so nobody would notice there. When a program plays, the names are spelled as badly as a package could spell them.
	static const bool bProgram = FCString::Strifind(FCommandLine::Get(), TEXT("-HataAutoplay")) || FCString::Strifind(FCommandLine::Get(), TEXT("-HataFlowCheck"));
	if (bProgram && GetWorld() && GetWorld()->IsGameWorld()) { Id = FName(*Id.ToString().ToUpper()); }
#endif
}
