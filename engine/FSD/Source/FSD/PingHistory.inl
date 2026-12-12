// Capture each replicated laser hit once and keep a bounded history per player.

// Find all live instances of one stock class using the world's class index.
void Gather(FPingGraph& G, UClass* Type, const TCHAR* Field)
{
    auto* All = G.Call(Gameplay::StaticClass(), TEXT("GetAllActorsOfClass"));
    Port(All, TEXT("ActorClass"))->DefaultObject = Type;
    G.Set(Field, Port(All, TEXT("OutActors")));
}

// Snapshot the upper bound before removal so resizing never skips an older row.
template <class Visit> void Backwards(FPingGraph& G, Visit Body)
{
    G.Set(TEXT("EndIndex"), G.Last(TEXT("Records")));
    G.Loop(TEXT("0"), G.Get(TEXT("EndIndex")), [&](Pin* Step) {
        auto* I = G.Calc(TEXT("Subtract_IntInt"), G.Get(TEXT("EndIndex")), Step);
        Body(I, G.At(TEXT("Records"), I));
    });
}

// Only the server variant can change game actors, and only while hosting.
void RemovePoint(UBlueprint* BP, UClass* View, bool Share)
{
    auto G = PingFunction(BP, TEXT("Forget"), {{TEXT("Row"), PingType(K2::PC_Int)}});
    auto* Row = PingInput(G, TEXT("Row"));
    auto* Record = G.At(TEXT("Records"), Row);
    DestroySpheres(G, View, Record);
    G.Call(UWidget::StaticClass(), TEXT("RemoveFromParent"), {}, Record);
    if (Share)
    {
        auto* Native = G.Get(TEXT("NativePoint"), Record, View);
        G.If(G.Calc(TEXT("BooleanAND"), G.Get(TEXT("Retained"), Record, View), G.Valid(Native)),
             [&] { G.Call(AActor::StaticClass(), TEXT("K2_DestroyActor"), {}, Native); });
    }
    G.Array(TEXT("Array_Remove"), TEXT("Records"), {{TEXT("IndexToRemove"), Row}});
}

// Repeated hits refresh the same target. A cave wall can hold many distinct surface hits.
void MakeRoom(UBlueprint* BP, UClass* View, int32 Capacity)
{
    auto G = PingFunction(BP, TEXT("MakeRoom"));
    G.Set(TEXT("Kept"), TEXT("0"));
    Backwards(G, [&](Pin* I, Pin* Record) {
        G.If(Same(G, G.Get(TEXT("Author"), Record, View), G.Get(TEXT("Sender"))), [&] {
            auto* SamePawn = G.Calc(TEXT("BooleanAND"), G.Valid(G.Cast(G.Get(TEXT("Hit")), APawn::StaticClass())),
                                    Same(G, G.Get(TEXT("Hit")), G.Get(TEXT("Follow"), Record, View)));
            auto* Distance =
                G.Value(Math::StaticClass(), TEXT("Vector_Distance"),
                        {{TEXT("V1"), G.Get(TEXT("AtPoint"))}, {TEXT("V2"), G.Get(TEXT("Point"), Record, View)}});
            // A 35 cm tolerance merges repeated clicks on the same small surface patch.
            auto* Repeat =
                G.Calc(TEXT("BooleanOR"), SamePawn, G.Calc(TEXT("LessEqual_FloatFloat"), Distance, TEXT("35")));
            auto* Full = G.Calc(TEXT("GreaterEqual_IntInt"), G.Get(TEXT("Kept")), FString::FromInt(Capacity - 1));
            G.If(
                G.Calc(TEXT("BooleanOR"), Repeat, Full), [&] { G.Local(TEXT("Forget"), {{TEXT("Row"), I}}); },
                [&] { G.Set(TEXT("Kept"), G.Calc(TEXT("Add_IntInt"), G.Get(TEXT("Kept")), TEXT("1"))); });
        });
    });
}

// Number the author's observed Ping events in this mission even when an old point expires.
void NextNumber(FPingGraph& G)
{
    auto* Index = Port(G.Array(TEXT("Array_Find"), TEXT("Authors"), {{TEXT("ItemToFind"), G.Get(TEXT("Sender"))}}),
                       TEXT("ReturnValue"));
    G.If(G.Calc(TEXT("EqualEqual_IntInt"), Index, TEXT("-1")), [&] {
        Append(G, TEXT("Authors"), G.Get(TEXT("Sender")));
        Append(G, TEXT("Totals"), TEXT("0"));
    });
    G.Set(TEXT("NextSerial"), G.Calc(TEXT("Add_IntInt"), G.At(TEXT("Totals"), Index), TEXT("1")));
    G.Put(TEXT("Totals"), Index, G.Get(TEXT("NextSerial")));
}

// Keep the stock actor alive across the next placement without touching the pointer's firing logic.
void ReleaseSlot(FPingGraph& G, UClass* View, Pin* Record, int32 Lifetime)
{
    auto* Mode = G.Value(Gameplay::StaticClass(), TEXT("GetGameMode"));
    // The solo laser pointer also orders Bosco. Leave that slot alone without teammates.
    G.If(G.Valid(Mode), [&] {
        auto* Players = G.Value(AGameModeBase::StaticClass(), TEXT("GetNumPlayers"), {}, Mode);
        G.Set(TEXT("Sharing"), G.Calc(TEXT("Greater_IntInt"), Players, TEXT("1")));
    });
    G.If(G.Get(TEXT("Sharing")), [&] {
        Gather(G, ALaserPointerItem::StaticClass(), TEXT("Lasers"));
        G.Loop(TEXT("0"), G.Last(TEXT("Lasers")), [&](Pin* I) {
            auto* Item = G.Cast(G.At(TEXT("Lasers"), I), ALaserPointerItem::StaticClass());
            auto* Current = G.Get(TEXT("ActiveMarker"), Item, ALaserPointerItem::StaticClass());
            G.If(Same(G, Current, G.Get(TEXT("Incoming"))), [&] {
                // Clear only the weak reference to this exact ball. The stock actor stays replicated.
                G.Set(TEXT("ActiveMarker"), TEXT(""), Item, ALaserPointerItem::StaticClass());
                G.Set(TEXT("Retained"), TEXT("true"), Record, View);
                G.Call(AActor::StaticClass(), TEXT("SetLifeSpan"), {{TEXT("InLifespan"), FString::FromInt(Lifetime)}},
                       G.Get(TEXT("Incoming")));
            });
        });
    });
}

// Bind a label to a new replicated actor before the next Ping retires it.
void Remember(UBlueprint* BP, UClass* View, bool Share, int32 Lifetime)
{
    auto G = PingFunction(BP, TEXT("RememberPoint"));
    auto* Marker = G.Get(TEXT("Incoming"));
    G.Set(TEXT("Hit"), G.Get(TEXT("LookAtActor"), Marker, ALaserPointerMarker::StaticClass()));
    G.Set(TEXT("AtPoint"), G.Value(AActor::StaticClass(), TEXT("K2_GetActorLocation"), {}, Marker));
    G.Local(TEXT("MakeRoom"));
    NextNumber(G);
    auto* Create = G.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), {{TEXT("OwningPlayer"), Viewer(G)}});
    Port(Create, TEXT("WidgetType"))->DefaultObject = View;
    auto* Record = G.Cast(Port(Create, TEXT("ReturnValue")), View);
    G.If(Not(G, G.Valid(Record)), [&] { G.Return(); });
    G.Set(TEXT("Author"), G.Get(TEXT("Sender")), Record, View);
    G.Set(TEXT("NativePoint"), Marker, Record, View);
    G.Set(TEXT("Point"), G.Get(TEXT("AtPoint")), Record, View);
    G.Set(TEXT("Born"), G.Now(), Record, View);
    G.Set(TEXT("Serial"), G.Get(TEXT("NextSerial")), Record, View);
    G.If(G.Valid(G.Get(TEXT("Hit"))), [&] {
        G.Set(TEXT("Tracked"), TEXT("true"), Record, View);
        G.Set(TEXT("Follow"), G.Get(TEXT("Hit")), Record, View);
        G.Set(TEXT("Offset"), RelativePoint(G, G.Get(TEXT("Hit")), G.Get(TEXT("AtPoint")), false), Record, View);
    });
    Append(G, TEXT("Records"), Record);
    G.Call(View, TEXT("ShowPing"), {}, Record);
    if (Share) ReleaseSlot(G, View, Record, Lifetime);
    G.If(Not(G, G.Get(TEXT("Retained"), Record, View)), [&] { PrepareSpheres(G, View, Record, Marker); });
}

// An unresolved owner can arrive after the marker. Retry until it resolves or leaves the world.
void Scan(UBlueprint* BP)
{
    auto G = PingFunction(BP, TEXT("ScanPoints"));
    G.If(Not(G, G.Valid(Viewer(G))), [&] { G.Return(); });
    Gather(G, ALaserPointerMarker::StaticClass(), TEXT("Live"));
    G.Array(TEXT("Array_Clear"), TEXT("Resolved"));
    G.Loop(TEXT("0"), G.Last(TEXT("Live")), [&](Pin* I) {
        auto* Candidate = G.At(TEXT("Live"), I);
        auto* Known =
            Port(G.Array(TEXT("Array_Contains"), TEXT("Seen"), {{TEXT("ItemToFind"), Candidate}}), TEXT("ReturnValue"));
        G.If(
            Known, [&] { Append(G, TEXT("Resolved"), Candidate); },
            [&] {
                G.Set(TEXT("Incoming"), G.Cast(Candidate, ALaserPointerMarker::StaticClass()));
                G.Set(TEXT("Sender"),
                      G.Value(ALaserPointerMarker::StaticClass(), TEXT("GetCharacter"), {}, G.Get(TEXT("Incoming"))));
                G.If(G.Valid(G.Get(TEXT("Sender"))), [&] {
                    G.Local(TEXT("RememberPoint"));
                    Append(G, TEXT("Resolved"), Candidate);
                });
            });
    });
    G.Set(TEXT("Seen"), G.Get(TEXT("Resolved")));
}

// Retire lost targets immediately. Network lifespan is not available on the receiving guest.
void Draw(UBlueprint* BP, UClass* View, int32 Lifetime)
{
    auto G = Override(BP, AActor::StaticClass(), TEXT("ReceiveTick"));
    G.If(G.Calc(TEXT("Greater_IntInt"), G.Length(TEXT("Records")), TEXT("0")), [&] {
        Backwards(G, [&](Pin* I, Pin* Record) {
            auto* Age = G.Calc(TEXT("Subtract_FloatFloat"), G.Now(), G.Get(TEXT("Born"), Record, View));
            auto* Ended = G.Calc(TEXT("GreaterEqual_FloatFloat"), Age, FString::FromInt(Lifetime));
            auto* Lost = G.Calc(TEXT("BooleanAND"), G.Get(TEXT("Tracked"), Record, View),
                                Not(G, G.Valid(G.Get(TEXT("Follow"), Record, View))));
            auto* Missing = Not(G, G.Valid(G.Get(TEXT("Author"), Record, View)));
            G.If(
                G.Calc(TEXT("BooleanOR"), Ended, G.Calc(TEXT("BooleanOR"), Lost, Missing)),
                [&] { G.Local(TEXT("Forget"), {{TEXT("Row"), I}}); },
                [&] { G.Call(View, TEXT("UpdatePing"), {}, Record); });
        });
    });
}

// Start one local mission observer, with no changes to stock assets or input bindings.
void MakeHistory(UClass* View, int32 Capacity, int32 Lifetime, bool Share)
{
    auto* BP = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), CreatePackage(InitPath), TEXT("InitCave"),
                                                       BPTYPE_Normal, UBlueprint::StaticClass(),
                                                       UBlueprintGeneratedClass::StaticClass());
    for (auto* Name : {TEXT("Seen"), TEXT("Live"), TEXT("Resolved")})
        Member(BP, Name, PingType(K2::PC_Object, AActor::StaticClass(), true));
    Member(BP, TEXT("StockLayers"), PingType(K2::PC_Object, UActorComponent::StaticClass(), true));
    Member(BP, TEXT("OldLayers"), PingType(K2::PC_Object, UStaticMeshComponent::StaticClass(), true));
    Member(BP, TEXT("Records"), PingType(K2::PC_Object, View, true));
    Member(BP, TEXT("Authors"), PingType(K2::PC_Object, APlayerCharacter::StaticClass(), true));
    Member(BP, TEXT("Totals"), PingType(K2::PC_Int, nullptr, true));
    Member(BP, TEXT("Incoming"), PingType(K2::PC_Object, ALaserPointerMarker::StaticClass()));
    Member(BP, TEXT("Sender"), PingType(K2::PC_Object, APlayerCharacter::StaticClass()));
    Member(BP, TEXT("Hit"), PingType(K2::PC_Object, AActor::StaticClass()));
    Member(BP, TEXT("AtPoint"), PingType(K2::PC_Struct, TBaseStructure<FVector>::Get()));
    for (auto* Name : {TEXT("NextSerial"), TEXT("EndIndex"), TEXT("Kept")})
        Member(BP, Name, PingType(K2::PC_Int));
    if (Share)
    {
        Member(BP, TEXT("Lasers"), PingType(K2::PC_Object, AActor::StaticClass(), true));
        Member(BP, TEXT("Sharing"), PingType(K2::PC_Boolean));
    }
    CompilePing(BP);
    RemovePoint(BP, View, Share);
    CompilePing(BP);
    MakeRoom(BP, View, Capacity);
    CompilePing(BP);
    Remember(BP, View, Share, Lifetime);
    CompilePing(BP);
    Scan(BP);
    Draw(BP, View, Lifetime);
    auto Begin = Override(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    // Detect ordinary rapid clicks without enumerating actors on every rendered frame.
    Begin.Call(System::StaticClass(), TEXT("K2_SetTimer"),
               {{TEXT("Object"), Begin.Self()},
                {TEXT("FunctionName"), TEXT("ScanPoints")},
                {TEXT("Time"), TEXT("0.04")},
                {TEXT("bLooping"), TEXT("true")}});
    auto End = Override(BP, AActor::StaticClass(), TEXT("ReceiveEndPlay"));
    End.Loop(TEXT("0"), End.Last(TEXT("Records")), [&](Pin* I) {
        End.Call(UWidget::StaticClass(), TEXT("RemoveFromParent"), {}, End.At(TEXT("Records"), I));
    });
    CompilePing(BP);
    // Let optional HUDs locate this local history without a hard package dependency.
    BP->GeneratedClass->GetDefaultObject<AActor>()->Tags.AddUnique(TEXT("MultiPing.History"));
    Save(BP, InitPath);
}
