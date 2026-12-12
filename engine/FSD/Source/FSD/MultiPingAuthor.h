// Commandlet that authors and cooks the Multi-Ping Blueprint assets.
#pragma once

#include "Commandlets/Commandlet.h"
#include "MultiPingAuthor.generated.h"

UCLASS()
class UMultiPingAuthorCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    // Generate InitCave or filter its cooked asset registry.
    virtual int32 Main(const FString& Params) override;
};
