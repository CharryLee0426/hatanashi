#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HataMovie.generated.h"

// Keeps every second frame of an unattended run as a picture, for looking at a fight afterwards: -HataMovie together with
// -HataAutoplay=... -HataAutoplayFast. The steps are fixed, so the film runs at the right speed however slowly it was made.
// It has no sound and says nothing about the frame rate. Tools/QA/record_movie.py starts the game and puts the film together.
UCLASS()
class UHataMovie : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void BeginFrame();
	void Keep(int32 Width, int32 Height, const TArray<FColor>& Pixels);

	FString Folder;
	int32 Frame = 0, Kept = 0, Asked = 0;
};
