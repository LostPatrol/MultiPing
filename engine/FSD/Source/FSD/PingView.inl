// Draw local markers at the projected world hit, with a compact author and age strip.

// Place a widget in logical units, leaving viewport scaling to the game.
void Place(UCanvasPanel* Parent, UWidget* Item, float X, float Y, float Width, float Height)
{
    auto* Slot = Parent->AddChildToCanvas(Item);
    Slot->SetPosition(FVector2D(X, Y));
    Slot->SetSize(FVector2D(Width, Height));
}

// Use one line for long names and numbers without letting them displace adjacent columns.
void AddLabel(UWidgetTree* Tree, UCanvasPanel* Parent, FName Name, float X, float Y, float Width, float Height,
              int32 Size, FLinearColor Color, EHorizontalAlignment Align, bool Bold = false)
{
    auto* Box = Tree->ConstructWidget<UScaleBox>();
    Box->SetStretch(EStretch::ScaleToFit);
    Box->SetStretchDirection(EStretchDirection::DownOnly);
    Box->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(Parent, Box, X, Y, Width, Height);
    auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Label->bIsVariable = true;
    auto Font = Label->Font;
    Font.Size = Size;
    Font.TypefaceFontName = Bold ? TEXT("Bold") : TEXT("Regular");
    Label->SetFont(Font);
    Label->SetColorAndOpacity(FSlateColor(Color));
    auto* Slot = CastChecked<UScaleBoxSlot>(Box->AddChild(Label));
    Slot->SetHorizontalAlignment(Align);
    Slot->SetVerticalAlignment(VAlign_Center);
}

// Paint a noninteractive background or accent.
void Paint(UWidgetTree* Tree, UCanvasPanel* Parent, float X, float Y, float W, float H, FLinearColor Color)
{
    auto* Block = Tree->ConstructWidget<UBorder>();
    Block->SetBrush(FSlateColorBrush(Color));
    Block->SetVisibility(ESlateVisibility::HitTestInvisible);
    Block->SetRenderTransformPivot(FVector2D::ZeroVector);
    Place(Parent, Block, X, Y, W, H);
}

// Place the label below the hit, clear of the original target name above it.
void MakeTree(UWidgetBlueprint* BP)
{
    auto* Tree = BP->WidgetTree;
    auto* Canvas = Tree->ConstructWidget<UCanvasPanel>();
    Tree->RootWidget = Canvas;
    Canvas->SetVisibility(ESlateVisibility::HitTestInvisible);
    const FLinearColor Mint = FLinearColor::FromSRGBColor(FColor(118, 255, 168)); // Shared status accent.
    Paint(Tree, Canvas, 21, 89, 158, 24, FLinearColor(.003f, .014f, .012f, .86f));
    Paint(Tree, Canvas, 21, 89, 3, 24, Mint);
    AddLabel(Tree, Canvas, TEXT("AuthorText"), 29, 89, 72, 24, 14, FLinearColor::White, HAlign_Left, true);
    AddLabel(Tree, Canvas, TEXT("NumberText"), 103, 89, 37, 24, 15, Mint, HAlign_Center, true);
    AddLabel(Tree, Canvas, TEXT("AgeText"), 141, 89, 32, 24, 14, FLinearColor::White, HAlign_Right);
}

// Supply a plain string to an existing Slate label.
void Label(FPingGraph& G, const TCHAR* Field, Pin* Value)
{
    auto* InText = G.Value(Text::StaticClass(), TEXT("Conv_StringToText"), {{TEXT("InString"), Value}});
    G.Call(UTextBlock::StaticClass(), TEXT("SetText"), {{TEXT("InText"), InText}}, G.Get(Field));
}

// Display the author and absolute sequence once, not every rendered frame.
void OpenView(UBlueprint* BP)
{
    auto G = PingFunction(BP, TEXT("ShowPing"));
    auto* State = G.Get(TEXT("PlayerState"), G.Get(TEXT("Author")), APawn::StaticClass());
    G.If(G.Valid(State), [&] {
        auto* Name = G.Value(APlayerState::StaticClass(), TEXT("GetPlayerName"), {}, State);
        Label(G, TEXT("AuthorText"), G.Str(TEXT("Left"), {{TEXT("SourceString"), Name}, {TEXT("Count"), TEXT("14")}}));
    });
    auto* Number = G.Str(TEXT("Conv_IntToString"), {{TEXT("InInt"), G.Get(TEXT("Serial"))}});
    Label(G, TEXT("NumberText"), Join(G, TEXT("#"), Number));
    G.Call(UUserWidget::StaticClass(), TEXT("AddToViewport"), {{TEXT("ZOrder"), TEXT("4")}}, G.Self());
    G.Call(UUserWidget::StaticClass(), TEXT("SetDesiredSizeInViewport"), {{TEXT("Size"), TEXT("(X=200,Y=120)")}},
           G.Self());
    G.Call(UUserWidget::StaticClass(), TEXT("SetAlignmentInViewport"),
           {{TEXT("Alignment"), TEXT("(X=0.5,Y=0.416667)")}}, G.Self());
}

// Project every frame while the camera moves, but change text only once a second.
void UpdateView(UBlueprint* BP)
{
    auto G = PingFunction(BP, TEXT("UpdatePing"));
    auto* Actor = G.Get(TEXT("Follow"));
    G.If(G.Valid(Actor), [&] { G.Set(TEXT("Point"), RelativePoint(G, Actor, G.Get(TEXT("Offset")), true)); });
    UpdateSpheres(G);
    auto* Project = G.Call(UWidgetLayoutLibrary::StaticClass(), TEXT("ProjectWorldLocationToWidgetPosition"),
                           {{TEXT("PlayerController"), Viewer(G)},
                            {TEXT("WorldLocation"), G.Get(TEXT("Point"))},
                            {TEXT("bPlayerViewportRelative"), TEXT("false")}});
    G.If(Not(G, Port(Project, TEXT("ReturnValue"))), [&] {
        G.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {{TEXT("InVisibility"), TEXT("Collapsed")}}, G.Self());
        G.Return();
    });
    G.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {{TEXT("InVisibility"), TEXT("HitTestInvisible")}}, G.Self());
    G.Call(UUserWidget::StaticClass(), TEXT("SetPositionInViewport"),
           {{TEXT("Position"), Port(Project, TEXT("ScreenPosition"))}, {TEXT("bRemoveDPIScale"), TEXT("false")}},
           G.Self());
    auto* Age = G.Calc(TEXT("FTrunc"), G.Calc(TEXT("Subtract_FloatFloat"), G.Now(), G.Get(TEXT("Born"))));
    G.If(Not(G, G.Calc(TEXT("EqualEqual_IntInt"), Age, G.Get(TEXT("Seconds")))), [&] {
        G.Set(TEXT("Seconds"), Age);
        Label(G, TEXT("AgeText"), Join(G, G.Str(TEXT("Conv_IntToString"), {{TEXT("InInt"), Age}}), TEXT("s")));
    });
}

// A local widget is also the point's record, so eviction cannot desynchronize state and display.
UClass* MakeView()
{
    auto* BP = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
        UUserWidget::StaticClass(), CreatePackage(ViewPath), TEXT("WBP_Ping"), BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass(), TEXT("MultiPing")));
    MakeTree(BP);
    Member(BP, TEXT("Author"), PingType(K2::PC_Object, APlayerCharacter::StaticClass()));
    Member(BP, TEXT("NativePoint"), PingType(K2::PC_Object, ALaserPointerMarker::StaticClass()));
    Member(BP, TEXT("Follow"), PingType(K2::PC_Object, AActor::StaticClass()));
    Member(BP, TEXT("Pieces"), PingType(K2::PC_Object, UStaticMeshComponent::StaticClass(), true));
    Member(BP, TEXT("Revealed"), PingType(K2::PC_Boolean));
    Member(BP, TEXT("Retained"), PingType(K2::PC_Boolean));
    Member(BP, TEXT("Tracked"), PingType(K2::PC_Boolean));
    Member(BP, TEXT("Point"), PingType(K2::PC_Struct, TBaseStructure<FVector>::Get()));
    Member(BP, TEXT("Offset"), PingType(K2::PC_Struct, TBaseStructure<FVector>::Get()));
    Member(BP, TEXT("Born"), PingType(K2::PC_Float));
    Member(BP, TEXT("Serial"), PingType(K2::PC_Int));
    Member(BP, TEXT("Seconds"), PingType(K2::PC_Int), TEXT("-1"));
    CompilePing(BP);
    OpenView(BP);
    UpdateView(BP);
    CompilePing(BP);
    Save(BP, ViewPath);
    return BP->GeneratedClass;
}
