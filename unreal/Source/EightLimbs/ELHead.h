#pragma once

#include "CoreMinimal.h"
#include "ELMesh.h"

/**
 * A human head sculpted in code, replacing Manny's mannequin head.
 *
 * It is one continuous surface (skull, jaw, cheekbones, nose, lips, chin, eye sockets with
 * almond-shaped lid openings and a neck that covers the opening left by hiding Manny's head),
 * built in Manny's reference component space: +Y forward, +X the fighter's left, +Z up, cm.
 * The skin material paints brows, stubble and lips by that same position.
 */
struct FELHead
{
	FELMesh Skin;          // head, neck and ears
	FELMesh Hair;          // short spikes over the crown (the skin material paints the cropped hair below them)
	FVector EyeCentre[2];  // eyeball centres, left then right
	float EyeRadius = 1.2f;

	static FELHead Build();
};
