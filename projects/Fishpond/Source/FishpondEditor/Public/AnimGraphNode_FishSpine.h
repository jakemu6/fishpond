// Editor graph node for FAnimNode_FishSpine ("Fish Spine" in the AnimGraph's Fish category).

#pragma once

#include "CoreMinimal.h"
#include "AnimGraphNode_SkeletalControlBase.h"
#include "AnimNode_FishSpine.h"
#include "AnimGraphNode_FishSpine.generated.h"

UCLASS()
class FISHPONDEDITOR_API UAnimGraphNode_FishSpine : public UAnimGraphNode_SkeletalControlBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Settings")
	FAnimNode_FishSpine Node;

	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetTooltipText() const override;
	virtual FString GetNodeCategory() const override { return TEXT("Fish"); }

protected:
	virtual FText GetControllerDescription() const override;
	virtual const FAnimNode_SkeletalControlBase* GetNode() const override { return &Node; }
};
