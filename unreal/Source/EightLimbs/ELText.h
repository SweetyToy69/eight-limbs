#pragma once

#include "CoreMinimal.h"
#include "Misc/StringFormatArg.h"

/** The game's text in the player's language (a setting on the home screen). */
namespace EL
{
	/** 0 English, 1 Thai. */
	extern int32 Lang;
	/** The UI text for an English string: itself in English, its Thai translation (ELText.cpp) in Thai. */
	FString Tr(const TCHAR* En);
	/** Tr, then fills {0}, {1}... with Args. */
	FString Trf(const TCHAR* En, const FStringFormatOrderedArguments& Args);
}
