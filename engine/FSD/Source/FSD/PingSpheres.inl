// Reuse the live marker's layered sphere geometry and class material locally.
// These components have no collision, network role, audio or targeting behavior.

// Store the game's own visible layers while the original marker is still alive.
void PrepareSpheres(FPingGraph& G, UClass* View, Pin* Record, Pin* Marker)
{
    auto* Components = G.Call(AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), {}, Marker);
    Port(Components, TEXT("ComponentClass"))->DefaultObject = UStaticMeshComponent::StaticClass();
    G.Set(TEXT("StockLayers"), Port(Components, TEXT("ReturnValue")));
    G.Loop(TEXT("0"), G.Last(TEXT("StockLayers")), [&](Pin* I) {
        auto* Source = G.Cast(G.At(TEXT("StockLayers"), I), UStaticMeshComponent::StaticClass());
        auto* Transform = G.Value(USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"), {}, Source);
        auto* Add =
            G.Call(AActor::StaticClass(), TEXT("AddComponentByClass"),
                   {{TEXT("bManualAttachment"), TEXT("true")}, {TEXT("RelativeTransform"), Transform}}, G.Self());
        Port(Add, TEXT("Class"))->DefaultObject = UStaticMeshComponent::StaticClass();
        auto* Piece = G.Cast(Port(Add, TEXT("ReturnValue")), UStaticMeshComponent::StaticClass());
        // The outer layer keeps the native ball's local identity after the game replaces it.
        G.If(G.Calc(TEXT("EqualEqual_IntInt"), I, TEXT("0")), [&] {
            auto* Name = G.Value(System::StaticClass(), TEXT("GetObjectName"), {{TEXT("Object"), Marker}});
            auto* Tag = G.Str(TEXT("Conv_StringToName"), {{TEXT("InString"), Name}});
            auto* Tags = G.Get(TEXT("ComponentTags"), Piece, UActorComponent::StaticClass());
            G.Call(Arrays::StaticClass(), TEXT("Array_Add"), {{TEXT("TargetArray"), Tags}, {TEXT("NewItem"), Tag}});
        });
        G.Call(USceneComponent::StaticClass(), TEXT("SetHiddenInGame"), {{TEXT("NewHidden"), TEXT("true")}}, Piece);
        G.Call(UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"),
               {{TEXT("NewType"), TEXT("NoCollision")}}, Piece);
        G.Call(UPrimitiveComponent::StaticClass(), TEXT("SetCastShadow"), {{TEXT("NewCastShadow"), TEXT("false")}},
               Piece);
        auto* Mesh = G.Get(TEXT("StaticMesh"), Source, UStaticMeshComponent::StaticClass());
        G.Call(UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), {{TEXT("NewMesh"), Mesh}}, Piece);
        auto* Material = G.Value(UPrimitiveComponent::StaticClass(), TEXT("GetMaterial"),
                                 {{TEXT("ElementIndex"), TEXT("0")}}, Source);
        G.Call(UPrimitiveComponent::StaticClass(), TEXT("SetMaterial"),
               {{TEXT("ElementIndex"), TEXT("0")}, {TEXT("Material"), Material}}, Piece);
        G.Call(Arrays::StaticClass(), TEXT("Array_Add"),
               {{TEXT("TargetArray"), G.Get(TEXT("Pieces"), Record, View)}, {TEXT("NewItem"), Piece}});
    });
    G.Array(TEXT("Array_Clear"), TEXT("StockLayers"));
}

// Reveal the world geometry only after native replacement. Stationary hits need no further writes.
void UpdateSpheres(FPingGraph& G)
{
    auto* Visible = G.Get(TEXT("Revealed"));
    auto* Lost = Not(G, G.Valid(G.Get(TEXT("NativePoint"))));
    auto* Moving = G.Get(TEXT("Tracked"));
    G.If(G.Calc(TEXT("BooleanAND"), Lost, G.Calc(TEXT("BooleanOR"), Moving, Not(G, Visible))), [&] {
        G.Loop(TEXT("0"), G.Last(TEXT("Pieces")), [&](Pin* I) {
            auto* Piece = G.At(TEXT("Pieces"), I);
            G.Call(USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"),
                   {{TEXT("NewLocation"), G.Get(TEXT("Point"))}, {TEXT("bTeleport"), TEXT("true")}}, Piece);
            G.If(Not(G, Visible), [&] {
                G.Call(USceneComponent::StaticClass(), TEXT("SetHiddenInGame"), {{TEXT("NewHidden"), TEXT("false")}},
                       Piece);
            });
        });
        G.Set(TEXT("Revealed"), TEXT("true"));
    });
}

// The initializer owns these components and is the only actor allowed to retire them.
void DestroySpheres(FPingGraph& G, UClass* View, Pin* Record)
{
    G.Set(TEXT("OldLayers"), G.Get(TEXT("Pieces"), Record, View));
    G.Loop(TEXT("0"), G.Last(TEXT("OldLayers")), [&](Pin* I) {
        G.Call(UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), {}, G.At(TEXT("OldLayers"), I));
    });
    G.Array(TEXT("Array_Clear"), TEXT("OldLayers"));
}
