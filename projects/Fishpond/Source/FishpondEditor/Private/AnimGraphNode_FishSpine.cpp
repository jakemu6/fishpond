#include "AnimGraphNode_FishSpine.h"

#define LOCTEXT_NAMESPACE "FishpondEditor"

FText UAnimGraphNode_FishSpine::GetControllerDescription() const
{
	return LOCTEXT("FishSpineDescription", "Fish Spine");
}

FText UAnimGraphNode_FishSpine::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return GetControllerDescription();
}

FText UAnimGraphNode_FishSpine::GetTooltipText() const
{
	return LOCTEXT("FishSpineTooltip",
		"Bends the head and spine with the body wave computed by the fish's SwimController, "
		"so the animation matches the tail beat that moves the fish.");
}

#undef LOCTEXT_NAMESPACE
