// Minimal editor declarations for FSD's existing marker objects. No module ships.
#pragma once

#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "StockPingTypes.generated.h"

UCLASS(Abstract, Blueprintable)
class APlayerCharacter : public APawn
{
    GENERATED_BODY()
};

UCLASS(Abstract, Blueprintable)
class ALaserPointerMarker : public AActor
{
    GENERATED_BODY()
public:
    // Replicated hit actor, absent on some terrain markers.
    UPROPERTY(BlueprintReadOnly, Transient)
    AActor* LookAtActor = nullptr;

    // The stock function resolves the author on receiving peers.
    UFUNCTION(BlueprintPure)
    APlayerCharacter* GetCharacter() const { return nullptr; }
};

UCLASS(Abstract, Blueprintable)
class ALaserPointerItem : public AActor
{
    GENERATED_BODY()
public:
    // Only the optional authoritative graph releases the last marker reference.
    UPROPERTY(BlueprintReadWrite, Transient)
    TWeakObjectPtr<ALaserPointerMarker> ActiveMarker;
};
