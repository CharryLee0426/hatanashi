#include "HataAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"

namespace
{
	struct FHataAnimProxy : public FAnimInstanceProxy
	{
		explicit FHataAnimProxy(UHataAnimInstance* Instance) : FAnimInstanceProxy(Instance), Body(Instance->Body) {}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			Body->Evaluate(Output);
			return true;
		}

		TSharedRef<FHataAnimBody> Body;
	};
}

FAnimInstanceProxy* UHataAnimInstance::CreateAnimInstanceProxy()
{
	return new FHataAnimProxy(this);
}
