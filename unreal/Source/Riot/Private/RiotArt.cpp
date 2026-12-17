#include "RiotArt.h"

FString RiotArt::PathOf(const TCHAR* Kind, const FString& Name, const TCHAR* Prefix, const TCHAR* Part)
{
	return FString::Printf(TEXT("/Game/Art/%s/%s/%s_%s_%s"), Kind, *Name, Prefix, *Name, Part);
}
