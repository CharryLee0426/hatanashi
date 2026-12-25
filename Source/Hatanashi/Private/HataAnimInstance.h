#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "HataAnimBody.h"
#include "HataAnimInstance.generated.h"

// Hands the pose of an FHataAnimBody to a skeletal mesh. No Blueprint and no node graph.
UCLASS(Transient, NotBlueprintable)
class UHataAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	TSharedRef<FHataAnimBody> Body = MakeShared<FHataAnimBody>();

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
