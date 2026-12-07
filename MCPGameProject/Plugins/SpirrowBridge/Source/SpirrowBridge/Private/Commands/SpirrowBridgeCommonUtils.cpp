#include "Commands/SpirrowBridgeCommonUtils.h"
#include "GameFramework/Actor.h"
#include "Engine/Blueprint.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Editor.h"
#include "WidgetBlueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "K2Node_Event.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_InputAction.h"
#include "K2Node_Self.h"
#include "EdGraphSchema_K2.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Logging/TokenizedMessage.h"
#include "EdGraphToken.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "UObject/UObjectIterator.h"
#include "Engine/Selection.h"
#include "EditorAssetLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "BlueprintNodeSpawner.h"
#include "BlueprintActionDatabase.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/Paths.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectGlobals.h"

// Struct types for specialized handling
#include "BehaviorTree/BehaviorTreeTypes.h"      // FBlackboardKeySelector
#include "DataProviders/AIDataProvider.h"        // FAIDataProviderFloatValue, FAIDataProviderIntValue, FAIDataProviderBoolValue

// BT primitive (SafeCreateBTGraphAndRuntimeNode) includes
#include "AIGraphTypes.h"                        // FGraphNodeClassData
#include "BehaviorTree/BTCompositeNode.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode.h"
#include "BehaviorTreeGraphNode_Composite.h"
#include "BehaviorTreeGraphNode_SimpleParallel.h"
#include "BehaviorTreeGraphNode_Task.h"
#include "BehaviorTreeGraphNode_SubtreeTask.h"

// ============================================
// JSON Response Utilities  
// ============================================

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::CreateErrorResponse(const FString& Message)
{
    return CreateErrorResponse(ESpirrowErrorCode::UnknownError, Message);
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::CreateErrorResponse(int32 ErrorCode, const FString& Message)
{
    TSharedPtr<FJsonObject> ResponseObject = MakeShared<FJsonObject>();
    ResponseObject->SetBoolField(TEXT("success"), false);
    ResponseObject->SetNumberField(TEXT("error_code"), ErrorCode);
    ResponseObject->SetStringField(TEXT("error"), Message);
    return ResponseObject;
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::CreateErrorResponse(int32 ErrorCode, const FString& Message, const TSharedPtr<FJsonObject>& Details)
{
    TSharedPtr<FJsonObject> ResponseObject = CreateErrorResponse(ErrorCode, Message);
    if (Details.IsValid())
    {
        ResponseObject->SetObjectField(TEXT("details"), Details);
    }
    return ResponseObject;
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::CreateSuccessResponse(const TSharedPtr<FJsonObject>& Data)
{
    TSharedPtr<FJsonObject> ResponseObject = MakeShared<FJsonObject>();
    ResponseObject->SetBoolField(TEXT("success"), true);
    
    if (Data.IsValid())
    {
        ResponseObject->SetObjectField(TEXT("data"), Data);
    }
    
    return ResponseObject;
}

void FSpirrowBridgeCommonUtils::GetIntArrayFromJson(const TSharedPtr<FJsonObject>& JsonObject, const FString& FieldName, TArray<int32>& OutArray)
{
    OutArray.Reset();
    
    if (!JsonObject->HasField(FieldName))
    {
        return;
    }
    
    const TArray<TSharedPtr<FJsonValue>>* JsonArray;
    if (JsonObject->TryGetArrayField(FieldName, JsonArray))
    {
        for (const TSharedPtr<FJsonValue>& Value : *JsonArray)
        {
            OutArray.Add((int32)Value->AsNumber());
        }
    }
}

void FSpirrowBridgeCommonUtils::GetFloatArrayFromJson(const TSharedPtr<FJsonObject>& JsonObject, const FString& FieldName, TArray<float>& OutArray)
{
    OutArray.Reset();
    
    if (!JsonObject->HasField(FieldName))
    {
        return;
    }
    
    const TArray<TSharedPtr<FJsonValue>>* JsonArray;
    if (JsonObject->TryGetArrayField(FieldName, JsonArray))
    {
        for (const TSharedPtr<FJsonValue>& Value : *JsonArray)
        {
            OutArray.Add((float)Value->AsNumber());
        }
    }
}

FVector2D FSpirrowBridgeCommonUtils::GetVector2DFromJson(const TSharedPtr<FJsonObject>& JsonObject, const FString& FieldName)
{
    FVector2D Result(0.0f, 0.0f);
    
    if (!JsonObject->HasField(FieldName))
    {
        return Result;
    }
    
    const TArray<TSharedPtr<FJsonValue>>* JsonArray;
    if (JsonObject->TryGetArrayField(FieldName, JsonArray) && JsonArray->Num() >= 2)
    {
        Result.X = (float)(*JsonArray)[0]->AsNumber();
        Result.Y = (float)(*JsonArray)[1]->AsNumber();
    }
    
    return Result;
}

FVector FSpirrowBridgeCommonUtils::GetVectorFromJson(const TSharedPtr<FJsonObject>& JsonObject, const FString& FieldName)
{
    FVector Result(0.0f, 0.0f, 0.0f);
    
    if (!JsonObject->HasField(FieldName))
    {
        return Result;
    }
    
    const TArray<TSharedPtr<FJsonValue>>* JsonArray;
    if (JsonObject->TryGetArrayField(FieldName, JsonArray) && JsonArray->Num() >= 3)
    {
        Result.X = (float)(*JsonArray)[0]->AsNumber();
        Result.Y = (float)(*JsonArray)[1]->AsNumber();
        Result.Z = (float)(*JsonArray)[2]->AsNumber();
    }
    
    return Result;
}

FRotator FSpirrowBridgeCommonUtils::GetRotatorFromJson(const TSharedPtr<FJsonObject>& JsonObject, const FString& FieldName)
{
    FRotator Result(0.0f, 0.0f, 0.0f);
    
    if (!JsonObject->HasField(FieldName))
    {
        return Result;
    }
    
    const TArray<TSharedPtr<FJsonValue>>* JsonArray;
    if (JsonObject->TryGetArrayField(FieldName, JsonArray) && JsonArray->Num() >= 3)
    {
        Result.Pitch = (float)(*JsonArray)[0]->AsNumber();
        Result.Yaw = (float)(*JsonArray)[1]->AsNumber();
        Result.Roll = (float)(*JsonArray)[2]->AsNumber();
    }
    
    return Result;
}

// Blueprint Utilities
UBlueprint* FSpirrowBridgeCommonUtils::FindBlueprint(const FString& BlueprintName, const FString& Path)
{
    return FindBlueprintByName(BlueprintName, Path);
}

UBlueprint* FSpirrowBridgeCommonUtils::FindBlueprintByName(const FString& BlueprintName, const FString& Path)
{
    // Normalize path to ensure it ends with /
    FString NormalizedPath = Path;
    if (!NormalizedPath.EndsWith(TEXT("/")))
    {
        NormalizedPath += TEXT("/");
    }

    // Construct asset path: /Path/BlueprintName.BlueprintName
    FString AssetPath = FString::Printf(TEXT("%s%s.%s"), *NormalizedPath, *BlueprintName, *BlueprintName);

    // Prefer in-memory object to avoid reloading a modified blueprint from disk
    UBlueprint* Blueprint = FindObject<UBlueprint>(nullptr, *AssetPath);
    if (!Blueprint)
    {
        Blueprint = LoadObject<UBlueprint>(nullptr, *AssetPath);
    }
    return Blueprint;
}

UEdGraph* FSpirrowBridgeCommonUtils::FindOrCreateEventGraph(UBlueprint* Blueprint)
{
    if (!Blueprint)
    {
        return nullptr;
    }
    
    // Try to find the event graph
    for (UEdGraph* Graph : Blueprint->UbergraphPages)
    {
        if (Graph->GetName().Contains(TEXT("EventGraph")))
        {
            return Graph;
        }
    }
    
    // Create a new event graph if none exists
    UEdGraph* NewGraph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, FName(TEXT("EventGraph")), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    FBlueprintEditorUtils::AddUbergraphPage(Blueprint, NewGraph);
    return NewGraph;
}

UEdGraph* FSpirrowBridgeCommonUtils::FindGraphByName(UBlueprint* Blueprint, const FString& GraphName)
{
    if (!Blueprint || GraphName.IsEmpty())
    {
        return nullptr;
    }

    UEdGraph* CaseInsensitiveMatch = nullptr;
    auto Search = [&](const TArray<TObjectPtr<UEdGraph>>& Graphs) -> UEdGraph*
    {
        for (UEdGraph* Graph : Graphs)
        {
            if (!Graph)
            {
                continue;
            }
            if (Graph->GetName() == GraphName)
            {
                return Graph;
            }
            if (!CaseInsensitiveMatch && Graph->GetName().Equals(GraphName, ESearchCase::IgnoreCase))
            {
                CaseInsensitiveMatch = Graph;
            }
        }
        return nullptr;
    };

    if (UEdGraph* Found = Search(Blueprint->UbergraphPages)) return Found;
    if (UEdGraph* Found = Search(Blueprint->FunctionGraphs)) return Found;
    if (UEdGraph* Found = Search(Blueprint->MacroGraphs)) return Found;
    return CaseInsensitiveMatch;
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ResolveTargetGraph(
    const TSharedPtr<FJsonObject>& Params, UBlueprint* Blueprint, UEdGraph*& OutGraph)
{
    OutGraph = nullptr;

    FString GraphName;
    if (Params.IsValid())
    {
        Params->TryGetStringField(TEXT("graph_name"), GraphName);
    }

    if (GraphName.IsEmpty())
    {
        OutGraph = FindOrCreateEventGraph(Blueprint);
        if (!OutGraph)
        {
            return CreateErrorResponse(ESpirrowErrorCode::GraphNotFound, TEXT("Failed to get event graph"));
        }
        return nullptr;
    }

    OutGraph = FindGraphByName(Blueprint, GraphName);
    if (!OutGraph)
    {
        TArray<FString> Names;
        if (Blueprint)
        {
            for (const UEdGraph* Graph : Blueprint->UbergraphPages) { if (Graph) Names.Add(Graph->GetName()); }
            for (const UEdGraph* Graph : Blueprint->FunctionGraphs) { if (Graph) Names.Add(Graph->GetName()); }
            for (const UEdGraph* Graph : Blueprint->MacroGraphs) { if (Graph) Names.Add(Graph->GetName()); }
        }
        return CreateErrorResponse(
            ESpirrowErrorCode::GraphNotFound,
            FString::Printf(TEXT("Graph '%s' not found. Graphs in this Blueprint: %s"),
                *GraphName, *FString::Join(Names, TEXT(", "))));
    }
    return nullptr;
}

void FSpirrowBridgeCommonUtils::SafeCompileBlueprint(UBlueprint* Blueprint)
{
    SpirrowBridgePrimitives::SafeCompileBlueprint(Blueprint);
}

void SpirrowBridgePrimitives::SafeCompileBlueprint(UBlueprint* Blueprint)
{
    if (!Blueprint) return;

    bool bNeedsFullCompile = (Blueprint->GeneratedClass == nullptr)
        || (Blueprint->GeneratedClass == Blueprint->SkeletonGeneratedClass);

    if (bNeedsFullCompile)
    {
        Blueprint->GeneratedClass = nullptr;
        FKismetEditorUtilities::GenerateBlueprintSkeleton(Blueprint, true);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
    }
    else
    {
        // 既にコンパイル済みの場合はDirtyマークのみ（再コンパイルはクラッシュの原因になる）
        Blueprint->MarkPackageDirty();
    }
}

void SpirrowBridgePrimitives::CompileBlueprintWithResults(UBlueprint* Blueprint, FBlueprintCompileReport& OutReport)
{
    OutReport = FBlueprintCompileReport();
    if (!Blueprint)
    {
        OutReport.Status = TEXT("Unknown");
        return;
    }

    // Same reconciliation as SafeCompileBlueprint: a Blueprint whose generated
    // class is missing or still aliases the skeleton needs a fresh skeleton
    // before the compiler may touch it.
    const bool bNeedsSkeleton = (Blueprint->GeneratedClass == nullptr)
        || (Blueprint->GeneratedClass == Blueprint->SkeletonGeneratedClass);
    if (bNeedsSkeleton)
    {
        Blueprint->GeneratedClass = nullptr;
        FKismetEditorUtilities::GenerateBlueprintSkeleton(Blueprint, true);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    }

    FCompilerResultsLog Results;
    Results.SetSourcePath(Blueprint->GetPathName());
    // Keep the messages in Results only; the caller gets them in the response.
    Results.bSilentMode = true;
    Results.bAnnotateMentionedNodes = true;

    // GC is skipped because this runs inside a bridge command; the editor's
    // regular GC collects the replaced class afterwards.
    FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, &Results);

    switch (Blueprint->Status)
    {
    case BS_UpToDate:             OutReport.Status = TEXT("UpToDate"); break;
    case BS_UpToDateWithWarnings: OutReport.Status = TEXT("UpToDateWithWarnings"); break;
    case BS_Error:                OutReport.Status = TEXT("Error"); break;
    case BS_Dirty:                OutReport.Status = TEXT("Dirty"); break;
    case BS_BeingCreated:         OutReport.Status = TEXT("BeingCreated"); break;
    default:                      OutReport.Status = TEXT("Unknown"); break;
    }

    for (const TSharedRef<FTokenizedMessage>& Message : Results.Messages)
    {
        const FString Text = Message->ToText().ToString();

        FBlueprintCompileReport::FMessage Entry;
        Entry.Text = Text;
        switch (Message->GetSeverity())
        {
        case EMessageSeverity::Error:
            OutReport.Errors.Add(Text);
            Entry.Severity = TEXT("error");
            break;
        case EMessageSeverity::PerformanceWarning:
            OutReport.Warnings.Add(Text);
            Entry.Severity = TEXT("performance_warning");
            break;
        case EMessageSeverity::Warning:
            OutReport.Warnings.Add(Text);
            Entry.Severity = TEXT("warning");
            break;
        default:
            Entry.Severity = TEXT("info");
            break;
        }

        // The compiler attaches the node (and sometimes the pin) a message is
        // about as an EdGraph token, already mapped back from its intermediate
        // copy to the node in the Blueprint's own graph. The first one names
        // the subject of the message.
        for (const TSharedRef<IMessageToken>& Token : Message->GetMessageTokens())
        {
            if (Token->GetType() != EMessageToken::EdGraph)
            {
                continue;
            }
            const FEdGraphToken& GraphToken = static_cast<const FEdGraphToken&>(Token.Get());
            const UEdGraphPin* Pin = GraphToken.GetPin();
            const UObject* GraphObject = GraphToken.GetGraphObject();
            const UEdGraphNode* Node = Pin ? Pin->GetOwningNodeUnchecked() : Cast<UEdGraphNode>(GraphObject);
            if (Node)
            {
                Entry.NodeId = Node->NodeGuid.ToString();
                Entry.NodeClass = Node->GetClass()->GetName();
                Entry.NodeName = FSpirrowBridgeCommonUtils::GetNodeInternalName(Node);
                if (const UEdGraph* NodeGraph = Node->GetGraph())
                {
                    Entry.Graph = NodeGraph->GetName();
                }
                if (Pin)
                {
                    Entry.PinName = Pin->PinName.ToString();
                }
                break;
            }
            if (const UEdGraph* TokenGraph = Cast<UEdGraph>(GraphObject))
            {
                Entry.Graph = TokenGraph->GetName();
            }
        }
        OutReport.Messages.Add(MoveTemp(Entry));
    }

    OutReport.bHasErrors = (Blueprint->Status == BS_Error) || OutReport.Errors.Num() > 0;
}

// BT 2-layer invariant primitive — template body. Explicit instantiations follow.
template <typename TGraphNode, typename TRuntimeBase>
TGraphNode* SpirrowBridgePrimitives::SafeCreateBTGraphAndRuntimeNode(
    UBehaviorTreeGraph* BTGraph,
    UClass* RuntimeNodeClass,
    const FName& RuntimeNodeName,
    const FString& OptionalDisplayName,
    FString& OutError)
{
    if (!BTGraph)
    {
        OutError = TEXT("BTGraph is null");
        return nullptr;
    }
    if (!RuntimeNodeClass)
    {
        OutError = TEXT("RuntimeNodeClass is null");
        return nullptr;
    }
    if (!RuntimeNodeClass->IsChildOf(TRuntimeBase::StaticClass()))
    {
        OutError = FString::Printf(
            TEXT("RuntimeNodeClass '%s' is not a child of expected base '%s'"),
            *RuntimeNodeClass->GetName(),
            *TRuntimeBase::StaticClass()->GetName());
        return nullptr;
    }

    FGraphNodeCreator<TGraphNode> NodeCreator(*BTGraph); // SPIRROW_PRIMITIVE_BYPASS: primitive impl
    TGraphNode* GraphNode = NodeCreator.CreateNode();
    if (!GraphNode)
    {
        OutError = TEXT("FGraphNodeCreator::CreateNode returned null");
        return nullptr;
    }

    // The runtime node belongs to the BehaviorTree asset, not to the editor-only graph node: UBehaviorTree::RootNode
    // points at it, and a node outered to a graph node is dropped when the asset is cooked (the cooked tree then has
    // no root and never runs). Decorators and services below already use the BehaviorTree as outer.
    TRuntimeBase* RuntimeNode = NewObject<TRuntimeBase>(
        BTGraph->GetOuter(),
        RuntimeNodeClass,
        RuntimeNodeName,
        RF_Transactional);

    if (!RuntimeNode)
    {
        OutError = FString::Printf(
            TEXT("NewObject failed for runtime class '%s'"),
            *RuntimeNodeClass->GetName());
        return nullptr;
    }

    GraphNode->NodeInstance = RuntimeNode;
    GraphNode->ClassData = FGraphNodeClassData(RuntimeNodeClass, TEXT(""));

    if (!OptionalDisplayName.IsEmpty())
    {
        RuntimeNode->NodeName = OptionalDisplayName;
    }

    NodeCreator.Finalize();
    return GraphNode;
}

// Explicit instantiations — every (TGraphNode, TRuntimeBase) pair the handlers use.
// SPIRROWBRIDGE_API on each instantiation exports the symbol from the module DLL;
// without it the template body (private to this TU) is unreachable from any other
// module that includes the public header — a link error, not a compile error.
template SPIRROWBRIDGE_API UBehaviorTreeGraphNode_Composite* SpirrowBridgePrimitives::SafeCreateBTGraphAndRuntimeNode<UBehaviorTreeGraphNode_Composite, UBTCompositeNode>(
    UBehaviorTreeGraph*, UClass*, const FName&, const FString&, FString&);
template SPIRROWBRIDGE_API UBehaviorTreeGraphNode_SimpleParallel* SpirrowBridgePrimitives::SafeCreateBTGraphAndRuntimeNode<UBehaviorTreeGraphNode_SimpleParallel, UBTCompositeNode>(
    UBehaviorTreeGraph*, UClass*, const FName&, const FString&, FString&);
template SPIRROWBRIDGE_API UBehaviorTreeGraphNode_Task* SpirrowBridgePrimitives::SafeCreateBTGraphAndRuntimeNode<UBehaviorTreeGraphNode_Task, UBTTaskNode>(
    UBehaviorTreeGraph*, UClass*, const FName&, const FString&, FString&);
template SPIRROWBRIDGE_API UBehaviorTreeGraphNode_SubtreeTask* SpirrowBridgePrimitives::SafeCreateBTGraphAndRuntimeNode<UBehaviorTreeGraphNode_SubtreeTask, UBTTaskNode>(
    UBehaviorTreeGraph*, UClass*, const FName&, const FString&, FString&);

// Blueprint node utilities
UK2Node_Event* FSpirrowBridgeCommonUtils::CreateEventNode(UEdGraph* Graph, const FString& EventName, const FVector2D& Position)
{
    if (!Graph)
    {
        return nullptr;
    }
    
    UBlueprint* Blueprint = FBlueprintEditorUtils::FindBlueprintForGraph(Graph);
    if (!Blueprint)
    {
        return nullptr;
    }
    
    // Check for existing event node with this exact name
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        UK2Node_Event* EventNode = Cast<UK2Node_Event>(Node);
        if (EventNode && EventNode->EventReference.GetMemberName() == FName(*EventName))
        {
            UE_LOG(LogTemp, Display, TEXT("Using existing event node with name %s (ID: %s)"), 
                *EventName, *EventNode->NodeGuid.ToString());
            return EventNode;
        }
    }

    // No existing node found, create a new one
    UK2Node_Event* EventNode = nullptr;
    
    // Find the function to create the event
    UClass* BlueprintClass = Blueprint->GeneratedClass;
    if (!BlueprintClass)
    {
        return nullptr;
    }
    UFunction* EventFunction = BlueprintClass->FindFunctionByName(FName(*EventName));
    
    if (EventFunction)
    {
        EventNode = NewObject<UK2Node_Event>(Graph);
        EventNode->EventReference.SetExternalMember(FName(*EventName), BlueprintClass);
        EventNode->NodePosX = Position.X;
        EventNode->NodePosY = Position.Y;
        Graph->AddNode(EventNode, true);
        EventNode->PostPlacedNewNode();
        EventNode->AllocateDefaultPins();
        UE_LOG(LogTemp, Display, TEXT("Created new event node with name %s (ID: %s)"), 
            *EventName, *EventNode->NodeGuid.ToString());
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to find function for event name: %s"), *EventName);
    }
    
    return EventNode;
}

UK2Node_CallFunction* FSpirrowBridgeCommonUtils::CreateFunctionCallNode(UEdGraph* Graph, UFunction* Function, const FVector2D& Position)
{
    if (!Graph || !Function)
    {
        return nullptr;
    }
    
    UK2Node_CallFunction* FunctionNode = NewObject<UK2Node_CallFunction>(Graph);
    FunctionNode->SetFromFunction(Function);
    FunctionNode->NodePosX = Position.X;
    FunctionNode->NodePosY = Position.Y;
    Graph->AddNode(FunctionNode, true);
    FunctionNode->CreateNewGuid();
    FunctionNode->PostPlacedNewNode();
    FunctionNode->AllocateDefaultPins();
    
    return FunctionNode;
}

UK2Node_VariableGet* FSpirrowBridgeCommonUtils::CreateVariableGetNode(UEdGraph* Graph, UBlueprint* Blueprint, const FString& VariableName, const FVector2D& Position)
{
    if (!Graph || !Blueprint)
    {
        return nullptr;
    }
    
    UK2Node_VariableGet* VariableGetNode = NewObject<UK2Node_VariableGet>(Graph);
    
    FName VarName(*VariableName);
    FProperty* Property = FindFProperty<FProperty>(Blueprint->GeneratedClass, VarName);
    
    if (Property)
    {
        VariableGetNode->VariableReference.SetFromField<FProperty>(Property, false);
        VariableGetNode->NodePosX = Position.X;
        VariableGetNode->NodePosY = Position.Y;
        Graph->AddNode(VariableGetNode, true);
        VariableGetNode->PostPlacedNewNode();
        VariableGetNode->AllocateDefaultPins();
        
        return VariableGetNode;
    }
    
    return nullptr;
}

UK2Node_VariableSet* FSpirrowBridgeCommonUtils::CreateVariableSetNode(UEdGraph* Graph, UBlueprint* Blueprint, const FString& VariableName, const FVector2D& Position)
{
    if (!Graph || !Blueprint)
    {
        return nullptr;
    }
    
    UK2Node_VariableSet* VariableSetNode = NewObject<UK2Node_VariableSet>(Graph);
    
    FName VarName(*VariableName);
    FProperty* Property = FindFProperty<FProperty>(Blueprint->GeneratedClass, VarName);
    
    if (Property)
    {
        VariableSetNode->VariableReference.SetFromField<FProperty>(Property, false);
        VariableSetNode->NodePosX = Position.X;
        VariableSetNode->NodePosY = Position.Y;
        Graph->AddNode(VariableSetNode, true);
        VariableSetNode->PostPlacedNewNode();
        VariableSetNode->AllocateDefaultPins();
        
        return VariableSetNode;
    }
    
    return nullptr;
}

UK2Node_InputAction* FSpirrowBridgeCommonUtils::CreateInputActionNode(UEdGraph* Graph, const FString& ActionName, const FVector2D& Position)
{
    if (!Graph)
    {
        return nullptr;
    }
    
    UK2Node_InputAction* InputActionNode = NewObject<UK2Node_InputAction>(Graph);
    InputActionNode->InputActionName = FName(*ActionName);
    InputActionNode->NodePosX = Position.X;
    InputActionNode->NodePosY = Position.Y;
    Graph->AddNode(InputActionNode, true);
    InputActionNode->CreateNewGuid();
    InputActionNode->PostPlacedNewNode();
    InputActionNode->AllocateDefaultPins();
    
    return InputActionNode;
}

UK2Node_Self* FSpirrowBridgeCommonUtils::CreateSelfReferenceNode(UEdGraph* Graph, const FVector2D& Position)
{
    if (!Graph)
    {
        return nullptr;
    }
    
    UK2Node_Self* SelfNode = NewObject<UK2Node_Self>(Graph);
    SelfNode->NodePosX = Position.X;
    SelfNode->NodePosY = Position.Y;
    Graph->AddNode(SelfNode, true);
    SelfNode->CreateNewGuid();
    SelfNode->PostPlacedNewNode();
    SelfNode->AllocateDefaultPins();
    
    return SelfNode;
}

bool FSpirrowBridgeCommonUtils::ConnectGraphNodes(UEdGraph* Graph, UEdGraphNode* SourceNode, const FString& SourcePinName, 
                                           UEdGraphNode* TargetNode, const FString& TargetPinName)
{
    if (!Graph || !SourceNode || !TargetNode)
    {
        return false;
    }
    
    FString IgnoredError;
    return ConnectGraphNodes(Graph, SourceNode, SourcePinName, TargetNode, TargetPinName, IgnoredError);
}

FString FSpirrowBridgeCommonUtils::GetNodeInternalName(const UEdGraphNode* Node)
{
    if (!Node)
    {
        return FString();
    }
    if (const UK2Node_Event* EventNode = Cast<UK2Node_Event>(Node))
    {
        return EventNode->GetFunctionName().ToString();
    }
    if (const UK2Node_CallFunction* CallNode = Cast<UK2Node_CallFunction>(Node))
    {
        return CallNode->GetFunctionName().ToString();
    }
    if (const UK2Node_Variable* VariableNode = Cast<UK2Node_Variable>(Node))
    {
        return VariableNode->GetVarName().ToString();
    }
    return Node->GetName();
}

bool FSpirrowBridgeCommonUtils::ConnectGraphNodes(UEdGraph* Graph, UEdGraphNode* SourceNode, const FString& SourcePinName,
                                           UEdGraphNode* TargetNode, const FString& TargetPinName, FString& OutError,
                                           FString* OutReasonCode)
{
    // Issue #39: OutError may carry the schema's own message, which is in the
    // editor's display language. The reason code is what a caller can test.
    auto Fail = [&OutError, OutReasonCode](const TCHAR* ReasonCode, const FString& Message)
    {
        OutError = Message;
        if (OutReasonCode)
        {
            *OutReasonCode = ReasonCode;
        }
        return false;
    };

    if (!Graph || !SourceNode || !TargetNode)
    {
        return Fail(TEXT("invalid_argument"), TEXT("Graph or node is null"));
    }

    UEdGraphPin* SourcePin = FindPin(SourceNode, SourcePinName, EGPD_Output);
    UEdGraphPin* TargetPin = FindPin(TargetNode, TargetPinName, EGPD_Input);
    if (!SourcePin)
    {
        return Fail(TEXT("source_pin_not_found"),
            FString::Printf(TEXT("Source node has no output pin named '%s'"), *SourcePinName));
    }
    if (!TargetPin)
    {
        return Fail(TEXT("target_pin_not_found"),
            FString::Printf(TEXT("Target node has no input pin named '%s'"), *TargetPinName));
    }

    // Issue #23: this used to be SourcePin->MakeLinkTo(TargetPin), which links
    // any two pins without asking anyone. Going through the schema is what the
    // editor does when the user drags a wire:
    //  - incompatible pins are refused, with the schema's reason;
    //  - both nodes get NotifyPinConnectionListChanged, which is how wildcard
    //    pins (Make Array / Make Set / Make Map) take the connected type;
    //  - a conversion node is inserted when the pins differ but the engine
    //    has a conversion (int -> string).
    const UEdGraphSchema* Schema = Graph->GetSchema();
    if (!Schema)
    {
        return Fail(TEXT("no_schema"), TEXT("Graph has no schema"));
    }

    const FPinConnectionResponse Response = Schema->CanCreateConnection(SourcePin, TargetPin);
    if (Response.Response == CONNECT_RESPONSE_DISALLOW)
    {
        return Fail(TEXT("schema_disallow"), Response.Message.IsEmpty()
            ? FString(TEXT("The graph schema does not allow this connection"))
            : Response.Message.ToString());
    }

    if (!Schema->TryCreateConnection(SourcePin, TargetPin))
    {
        return Fail(TEXT("schema_failed"), Response.Message.IsEmpty()
            ? FString(TEXT("The graph schema failed to create this connection"))
            : Response.Message.ToString());
    }
    return true;
}

// ---------------------------------------------------------------------------
// Type names -> pin types (Issue #23)
// ---------------------------------------------------------------------------
namespace
{
    template <typename TObject>
    TObject* FindTypeObjectByName(const FString& Name)
    {
        if (Name.IsEmpty())
        {
            return nullptr;
        }
        if (Name.StartsWith(TEXT("/")))
        {
            if (TObject* Found = FindObject<TObject>(nullptr, *Name))
            {
                return Found;
            }
            return LoadObject<TObject>(nullptr, *Name);
        }
        return FindFirstObject<TObject>(*Name, EFindFirstObjectOptions::NativeFirst);
    }

    /** Text inside the outermost <...>, or false when TypeString is not Head<...>. */
    bool SplitWrapper(const FString& TypeString, FString& OutHead, FString& OutInner)
    {
        int32 Open = INDEX_NONE;
        if (!TypeString.FindChar(TEXT('<'), Open) || !TypeString.EndsWith(TEXT(">")))
        {
            return false;
        }
        OutHead = TypeString.Left(Open).TrimStartAndEnd();
        OutInner = TypeString.Mid(Open + 1, TypeString.Len() - Open - 2).TrimStartAndEnd();
        return true;
    }

    bool ResolveTerminalType(const FString& InName, FEdGraphTerminalType& Out, FString& OutError)
    {
        const FString Name = InName.TrimStartAndEnd();
        const FString Lower = Name.ToLower();
        Out = FEdGraphTerminalType();

        if (Lower == TEXT("bool") || Lower == TEXT("boolean")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_Boolean; return true; }
        if (Lower == TEXT("byte") || Lower == TEXT("uint8")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_Byte; return true; }
        if (Lower == TEXT("int") || Lower == TEXT("integer") || Lower == TEXT("int32")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_Int; return true; }
        if (Lower == TEXT("int64") || Lower == TEXT("integer64")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_Int64; return true; }
        if (Lower == TEXT("float") || Lower == TEXT("double") || Lower == TEXT("real"))
        {
            // "Float" in the Blueprint editor is double precision.
            Out.TerminalCategory = UEdGraphSchema_K2::PC_Real;
            Out.TerminalSubCategory = UEdGraphSchema_K2::PC_Double;
            return true;
        }
        if (Lower == TEXT("float32") || Lower == TEXT("singlefloat"))
        {
            Out.TerminalCategory = UEdGraphSchema_K2::PC_Real;
            Out.TerminalSubCategory = UEdGraphSchema_K2::PC_Float;
            return true;
        }
        if (Lower == TEXT("string") || Lower == TEXT("fstring")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_String; return true; }
        if (Lower == TEXT("name") || Lower == TEXT("fname")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_Name; return true; }
        if (Lower == TEXT("text") || Lower == TEXT("ftext")) { Out.TerminalCategory = UEdGraphSchema_K2::PC_Text; return true; }

        // Object<Class> / Class<Class> / SoftObject<Class> / SoftClass<Class>
        FString Head, Inner;
        if (SplitWrapper(Name, Head, Inner))
        {
            const FString HeadLower = Head.ToLower();
            FName Category;
            if (HeadLower == TEXT("object")) Category = UEdGraphSchema_K2::PC_Object;
            else if (HeadLower == TEXT("class")) Category = UEdGraphSchema_K2::PC_Class;
            else if (HeadLower == TEXT("softobject")) Category = UEdGraphSchema_K2::PC_SoftObject;
            else if (HeadLower == TEXT("softclass")) Category = UEdGraphSchema_K2::PC_SoftClass;
            else
            {
                OutError = FString::Printf(TEXT("'%s' cannot be used here (containers cannot be nested, and the only wrappers are Object<>, Class<>, SoftObject<>, SoftClass<>)"), *Name);
                return false;
            }
            UClass* Class = FSpirrowBridgeCommonUtils::FindClassByNameAnywhere(Inner);
            if (!Class)
            {
                OutError = FString::Printf(TEXT("Class not found: %s"), *Inner);
                return false;
            }
            Out.TerminalCategory = Category;
            Out.TerminalSubCategoryObject = Class;
            return true;
        }

        // Struct, with or without the F prefix.
        UScriptStruct* Struct = FindTypeObjectByName<UScriptStruct>(Name);
        if (!Struct && Name.Len() > 1 && Name[0] == TEXT('F') && FChar::IsUpper(Name[1]))
        {
            Struct = FindTypeObjectByName<UScriptStruct>(Name.RightChop(1));
        }
        if (Struct)
        {
            Out.TerminalCategory = UEdGraphSchema_K2::PC_Struct;
            Out.TerminalSubCategoryObject = Struct;
            return true;
        }

        if (UEnum* Enum = FindTypeObjectByName<UEnum>(Name))
        {
            Out.TerminalCategory = UEdGraphSchema_K2::PC_Byte;
            Out.TerminalSubCategoryObject = Enum;
            return true;
        }

        // A class name means an object reference of that class.
        if (UClass* Class = FSpirrowBridgeCommonUtils::FindClassByNameAnywhere(Name))
        {
            Out.TerminalCategory = UEdGraphSchema_K2::PC_Object;
            Out.TerminalSubCategoryObject = Class;
            return true;
        }

        OutError = FString::Printf(TEXT("Unknown type '%s' (not a built-in type, struct, enum or class)"), *Name);
        return false;
    }

    FString DescribeTerminal(const FName& Category, const FName& SubCategory, const UObject* SubObject)
    {
        FString Text = Category.ToString();
        if (SubObject)
        {
            Text += TEXT(":") + SubObject->GetName();
        }
        else if (!SubCategory.IsNone())
        {
            Text += TEXT(":") + SubCategory.ToString();
        }
        return Text;
    }
}

bool FSpirrowBridgeCommonUtils::ResolvePinTypeFromString(const FString& TypeString, FEdGraphPinType& OutPinType, FString& OutError)
{
    OutPinType = FEdGraphPinType();
    const FString Trimmed = TypeString.TrimStartAndEnd();
    if (Trimmed.IsEmpty())
    {
        OutError = TEXT("Type is empty");
        return false;
    }

    EPinContainerType Container = EPinContainerType::None;
    FString KeyName = Trimmed;
    FString ValueName;

    FString Head, Inner;
    if (SplitWrapper(Trimmed, Head, Inner))
    {
        const FString HeadLower = Head.ToLower();
        if (HeadLower == TEXT("array") || HeadLower == TEXT("tarray"))
        {
            Container = EPinContainerType::Array;
            KeyName = Inner;
        }
        else if (HeadLower == TEXT("set") || HeadLower == TEXT("tset"))
        {
            Container = EPinContainerType::Set;
            KeyName = Inner;
        }
        else if (HeadLower == TEXT("map") || HeadLower == TEXT("tmap"))
        {
            Container = EPinContainerType::Map;
            // Split on the comma that is not inside a nested <...>.
            int32 Depth = 0;
            int32 Comma = INDEX_NONE;
            for (int32 i = 0; i < Inner.Len(); ++i)
            {
                const TCHAR Ch = Inner[i];
                if (Ch == TEXT('<')) ++Depth;
                else if (Ch == TEXT('>')) --Depth;
                else if (Ch == TEXT(',') && Depth == 0)
                {
                    Comma = i;
                    break;
                }
            }
            if (Comma == INDEX_NONE)
            {
                OutError = FString::Printf(TEXT("Map needs a key and a value type: Map<Key,Value> (got '%s')"), *Trimmed);
                return false;
            }
            KeyName = Inner.Left(Comma);
            ValueName = Inner.Mid(Comma + 1);
        }
    }

    FEdGraphTerminalType Key;
    if (!ResolveTerminalType(KeyName, Key, OutError))
    {
        return false;
    }
    OutPinType.PinCategory = Key.TerminalCategory;
    OutPinType.PinSubCategory = Key.TerminalSubCategory;
    OutPinType.PinSubCategoryObject = Key.TerminalSubCategoryObject;
    OutPinType.ContainerType = Container;

    if (Container == EPinContainerType::Map)
    {
        FEdGraphTerminalType Value;
        if (!ResolveTerminalType(ValueName, Value, OutError))
        {
            return false;
        }
        OutPinType.PinValueType = Value;
    }
    return true;
}

FString FSpirrowBridgeCommonUtils::DescribePinType(const FEdGraphPinType& PinType)
{
    const FString Key = DescribeTerminal(PinType.PinCategory, PinType.PinSubCategory, PinType.PinSubCategoryObject.Get());
    switch (PinType.ContainerType)
    {
    case EPinContainerType::Array:
        return FString::Printf(TEXT("Array<%s>"), *Key);
    case EPinContainerType::Set:
        return FString::Printf(TEXT("Set<%s>"), *Key);
    case EPinContainerType::Map:
        return FString::Printf(TEXT("Map<%s,%s>"), *Key,
            *DescribeTerminal(PinType.PinValueType.TerminalCategory, PinType.PinValueType.TerminalSubCategory,
                PinType.PinValueType.TerminalSubCategoryObject.Get()));
    default:
        return Key;
    }
}

UEdGraphPin* FSpirrowBridgeCommonUtils::FindPin(UEdGraphNode* Node, const FString& PinName, EEdGraphPinDirection Direction)
{
    if (!Node)
    {
        return nullptr;
    }
    
    // Log all pins for debugging
    UE_LOG(LogTemp, Display, TEXT("FindPin: Looking for pin '%s' (Direction: %d) in node '%s'"), 
           *PinName, (int32)Direction, *Node->GetName());
    
    for (UEdGraphPin* Pin : Node->Pins)
    {
        UE_LOG(LogTemp, Display, TEXT("  - Available pin: '%s', Direction: %d, Category: %s"), 
               *Pin->PinName.ToString(), (int32)Pin->Direction, *Pin->PinType.PinCategory.ToString());
    }
    
    // First try exact match
    for (UEdGraphPin* Pin : Node->Pins)
    {
        if (Pin->PinName.ToString() == PinName && (Direction == EGPD_MAX || Pin->Direction == Direction))
        {
            UE_LOG(LogTemp, Display, TEXT("  - Found exact matching pin: '%s'"), *Pin->PinName.ToString());
            return Pin;
        }
    }
    
    // If no exact match and we're looking for a component reference, try case-insensitive match
    for (UEdGraphPin* Pin : Node->Pins)
    {
        if (Pin->PinName.ToString().Equals(PinName, ESearchCase::IgnoreCase) && 
            (Direction == EGPD_MAX || Pin->Direction == Direction))
        {
            UE_LOG(LogTemp, Display, TEXT("  - Found case-insensitive matching pin: '%s'"), *Pin->PinName.ToString());
            return Pin;
        }
    }
    
    // If we're looking for a component output and didn't find it by name, try to find the first data output pin
    if (Direction == EGPD_Output && Cast<UK2Node_VariableGet>(Node) != nullptr)
    {
        for (UEdGraphPin* Pin : Node->Pins)
        {
            if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec)
            {
                UE_LOG(LogTemp, Display, TEXT("  - Found fallback data output pin: '%s'"), *Pin->PinName.ToString());
                return Pin;
            }
        }
    }
    
    UE_LOG(LogTemp, Warning, TEXT("  - No matching pin found for '%s'"), *PinName);
    return nullptr;
}

// Actor utilities
TSharedPtr<FJsonValue> FSpirrowBridgeCommonUtils::ActorToJson(AActor* Actor)
{
    if (!Actor)
    {
        return MakeShared<FJsonValueNull>();
    }
    
    TSharedPtr<FJsonObject> ActorObject = MakeShared<FJsonObject>();
    ActorObject->SetStringField(TEXT("name"), Actor->GetName());
    ActorObject->SetStringField(TEXT("class"), Actor->GetClass()->GetName());
    
    FVector Location = Actor->GetActorLocation();
    TArray<TSharedPtr<FJsonValue>> LocationArray;
    LocationArray.Add(MakeShared<FJsonValueNumber>(Location.X));
    LocationArray.Add(MakeShared<FJsonValueNumber>(Location.Y));
    LocationArray.Add(MakeShared<FJsonValueNumber>(Location.Z));
    ActorObject->SetArrayField(TEXT("location"), LocationArray);
    
    FRotator Rotation = Actor->GetActorRotation();
    TArray<TSharedPtr<FJsonValue>> RotationArray;
    RotationArray.Add(MakeShared<FJsonValueNumber>(Rotation.Pitch));
    RotationArray.Add(MakeShared<FJsonValueNumber>(Rotation.Yaw));
    RotationArray.Add(MakeShared<FJsonValueNumber>(Rotation.Roll));
    ActorObject->SetArrayField(TEXT("rotation"), RotationArray);
    
    FVector Scale = Actor->GetActorScale3D();
    TArray<TSharedPtr<FJsonValue>> ScaleArray;
    ScaleArray.Add(MakeShared<FJsonValueNumber>(Scale.X));
    ScaleArray.Add(MakeShared<FJsonValueNumber>(Scale.Y));
    ScaleArray.Add(MakeShared<FJsonValueNumber>(Scale.Z));
    ActorObject->SetArrayField(TEXT("scale"), ScaleArray);
    
    return MakeShared<FJsonValueObject>(ActorObject);
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ActorToJsonObject(AActor* Actor, bool bDetailed)
{
    if (!Actor)
    {
        return nullptr;
    }
    
    TSharedPtr<FJsonObject> ActorObject = MakeShared<FJsonObject>();
    ActorObject->SetStringField(TEXT("name"), Actor->GetName());
    ActorObject->SetStringField(TEXT("class"), Actor->GetClass()->GetName());
    
    FVector Location = Actor->GetActorLocation();
    TArray<TSharedPtr<FJsonValue>> LocationArray;
    LocationArray.Add(MakeShared<FJsonValueNumber>(Location.X));
    LocationArray.Add(MakeShared<FJsonValueNumber>(Location.Y));
    LocationArray.Add(MakeShared<FJsonValueNumber>(Location.Z));
    ActorObject->SetArrayField(TEXT("location"), LocationArray);
    
    FRotator Rotation = Actor->GetActorRotation();
    TArray<TSharedPtr<FJsonValue>> RotationArray;
    RotationArray.Add(MakeShared<FJsonValueNumber>(Rotation.Pitch));
    RotationArray.Add(MakeShared<FJsonValueNumber>(Rotation.Yaw));
    RotationArray.Add(MakeShared<FJsonValueNumber>(Rotation.Roll));
    ActorObject->SetArrayField(TEXT("rotation"), RotationArray);
    
    FVector Scale = Actor->GetActorScale3D();
    TArray<TSharedPtr<FJsonValue>> ScaleArray;
    ScaleArray.Add(MakeShared<FJsonValueNumber>(Scale.X));
    ScaleArray.Add(MakeShared<FJsonValueNumber>(Scale.Y));
    ScaleArray.Add(MakeShared<FJsonValueNumber>(Scale.Z));
    ActorObject->SetArrayField(TEXT("scale"), ScaleArray);
    
    return ActorObject;
}

UK2Node_Event* FSpirrowBridgeCommonUtils::FindExistingEventNode(UEdGraph* Graph, const FString& EventName)
{
    if (!Graph)
    {
        return nullptr;
    }

    // Look for existing event nodes
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        UK2Node_Event* EventNode = Cast<UK2Node_Event>(Node);
        if (EventNode && EventNode->EventReference.GetMemberName() == FName(*EventName))
        {
            UE_LOG(LogTemp, Display, TEXT("Found existing event node with name: %s"), *EventName);
            return EventNode;
        }
    }

    return nullptr;
}

bool FSpirrowBridgeCommonUtils::SetObjectProperty(UObject* Object, const FString& PropertyName,
                                     const TSharedPtr<FJsonValue>& Value, FString& OutErrorMessage)
{
    if (!Object)
    {
        OutErrorMessage = TEXT("Invalid object");
        return false;
    }

    // ============================================
    // Dot notation support for TMap entry access
    // e.g. "IntProperties.StabilityMax" → set single entry in TMap
    // ============================================
    FString MapPropertyName, MapKeyName;
    if (PropertyName.Split(TEXT("."), &MapPropertyName, &MapKeyName))
    {
        FProperty* MapProp = nullptr;
        UClass* SearchClass = Object->GetClass();
        while (SearchClass && !MapProp)
        {
            MapProp = SearchClass->FindPropertyByName(*MapPropertyName);
            if (!MapProp) SearchClass = SearchClass->GetSuperClass();
        }

        if (!MapProp)
        {
            OutErrorMessage = FString::Printf(TEXT("Property not found: %s"), *MapPropertyName);
            return false;
        }

        FMapProperty* MapProperty = CastField<FMapProperty>(MapProp);
        if (!MapProperty)
        {
            OutErrorMessage = FString::Printf(TEXT("Property %s is not a TMap (dot notation requires TMap)"), *MapPropertyName);
            return false;
        }

        void* MapAddr = MapProperty->ContainerPtrToValuePtr<void>(Object);
        FScriptMapHelper MapHelper(MapProperty, MapAddr);
        FProperty* KeyProp = MapProperty->KeyProp;
        FProperty* ValueProp = MapProperty->ValueProp;

        // Find existing key or add new entry
        int32 FoundIndex = INDEX_NONE;
        if (CastField<FNameProperty>(KeyProp))
        {
            FName SearchKey(*MapKeyName);
            for (int32 i = 0; i < MapHelper.GetMaxIndex(); ++i)
            {
                if (MapHelper.IsValidIndex(i))
                {
                    FName ExistingKey;
                    KeyProp->GetValue_InContainer(MapHelper.GetKeyPtr(i), &ExistingKey);
                    if (ExistingKey == SearchKey)
                    {
                        FoundIndex = i;
                        break;
                    }
                }
            }
        }
        else if (CastField<FStrProperty>(KeyProp))
        {
            for (int32 i = 0; i < MapHelper.GetMaxIndex(); ++i)
            {
                if (MapHelper.IsValidIndex(i))
                {
                    FString ExistingKey;
                    KeyProp->GetValue_InContainer(MapHelper.GetKeyPtr(i), &ExistingKey);
                    if (ExistingKey == MapKeyName)
                    {
                        FoundIndex = i;
                        break;
                    }
                }
            }
        }
        else
        {
            OutErrorMessage = FString::Printf(TEXT("Unsupported TMap key type for dot notation: %s"), *KeyProp->GetCPPType());
            return false;
        }

        // null value = delete entry
        if (!Value.IsValid() || Value->IsNull())
        {
            if (FoundIndex != INDEX_NONE)
            {
                MapHelper.RemoveAt(FoundIndex);
                MapHelper.Rehash();
                UE_LOG(LogTemp, Display, TEXT("Removed TMap entry %s[%s] on %s"), *MapPropertyName, *MapKeyName, *Object->GetName());
                return true;
            }
            else
            {
                OutErrorMessage = FString::Printf(TEXT("TMap key '%s' not found in %s (nothing to delete)"), *MapKeyName, *MapPropertyName);
                return false;
            }
        }

        if (FoundIndex == INDEX_NONE)
        {
            FoundIndex = MapHelper.AddDefaultValue_Invalid_NeedsRehash();
            // Set the key
            if (FNameProperty* NameKeyProp = CastField<FNameProperty>(KeyProp))
            {
                NameKeyProp->SetPropertyValue(MapHelper.GetKeyPtr(FoundIndex), FName(*MapKeyName));
            }
            else if (FStrProperty* StrKeyProp = CastField<FStrProperty>(KeyProp))
            {
                StrKeyProp->SetPropertyValue(MapHelper.GetKeyPtr(FoundIndex), MapKeyName);
            }
        }

        // Set the value
        uint8* ValueAddr = MapHelper.GetValuePtr(FoundIndex);
        bool bSuccess = false;
        if (FIntProperty* IntProp = CastField<FIntProperty>(ValueProp))
        {
            IntProp->SetPropertyValue(ValueAddr, static_cast<int32>(Value->AsNumber()));
            bSuccess = true;
        }
        else if (FFloatProperty* FloatProp = CastField<FFloatProperty>(ValueProp))
        {
            FloatProp->SetPropertyValue(ValueAddr, static_cast<float>(Value->AsNumber()));
            bSuccess = true;
        }
        else if (FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(ValueProp))
        {
            DoubleProp->SetPropertyValue(ValueAddr, Value->AsNumber());
            bSuccess = true;
        }
        else if (FBoolProperty* BoolProp = CastField<FBoolProperty>(ValueProp))
        {
            BoolProp->SetPropertyValue(ValueAddr, Value->AsBool());
            bSuccess = true;
        }
        else if (FStrProperty* StrProp = CastField<FStrProperty>(ValueProp))
        {
            StrProp->SetPropertyValue(ValueAddr, Value->AsString());
            bSuccess = true;
        }
        else if (FNameProperty* NameProp = CastField<FNameProperty>(ValueProp))
        {
            NameProp->SetPropertyValue(ValueAddr, FName(*Value->AsString()));
            bSuccess = true;
        }
        else
        {
            OutErrorMessage = FString::Printf(TEXT("Unsupported TMap value type: %s"), *ValueProp->GetCPPType());
            return false;
        }

        if (bSuccess)
        {
            MapHelper.Rehash();
            UE_LOG(LogTemp, Display, TEXT("Set TMap entry %s[%s] on %s"), *MapPropertyName, *MapKeyName, *Object->GetName());
        }
        return bSuccess;
    }

    // Search through class hierarchy for the property
    FProperty* Property = nullptr;
    UClass* CurrentClass = Object->GetClass();

    while (CurrentClass && !Property)
    {
        Property = CurrentClass->FindPropertyByName(*PropertyName);
        if (!Property)
        {
            CurrentClass = CurrentClass->GetSuperClass();
        }
    }

    if (!Property)
    {
        // Log available properties for debugging
        UE_LOG(LogTemp, Warning, TEXT("SetObjectProperty - Property '%s' not found. Available properties:"), *PropertyName);
        for (TFieldIterator<FProperty> PropIt(Object->GetClass()); PropIt; ++PropIt)
        {
            UE_LOG(LogTemp, Warning, TEXT("  - %s (%s)"), *PropIt->GetName(), *PropIt->GetCPPType());
        }
        OutErrorMessage = FString::Printf(TEXT("Property not found: %s"), *PropertyName);
        return false;
    }

    void* PropertyAddr = Property->ContainerPtrToValuePtr<void>(Object);
    
    // Handle different property types
    if (Property->IsA<FBoolProperty>())
    {
        ((FBoolProperty*)Property)->SetPropertyValue(PropertyAddr, Value->AsBool());
        return true;
    }
    else if (Property->IsA<FIntProperty>())
    {
        int32 IntValue = static_cast<int32>(Value->AsNumber());
        FIntProperty* IntProperty = CastField<FIntProperty>(Property);
        if (IntProperty)
        {
            IntProperty->SetPropertyValue_InContainer(Object, IntValue);
            return true;
        }
    }
    else if (Property->IsA<FFloatProperty>())
    {
        ((FFloatProperty*)Property)->SetPropertyValue(PropertyAddr, Value->AsNumber());
        return true;
    }
    else if (Property->IsA<FStrProperty>())
    {
        ((FStrProperty*)Property)->SetPropertyValue(PropertyAddr, Value->AsString());
        return true;
    }
    else if (Property->IsA<FByteProperty>())
    {
        FByteProperty* ByteProp = CastField<FByteProperty>(Property);
        UEnum* EnumDef = ByteProp ? ByteProp->GetIntPropertyEnum() : nullptr;
        
        // If this is a TEnumAsByte property (has associated enum)
        if (EnumDef)
        {
            // Handle numeric value
            if (Value->Type == EJson::Number)
            {
                uint8 ByteValue = static_cast<uint8>(Value->AsNumber());
                ByteProp->SetPropertyValue(PropertyAddr, ByteValue);
                
                UE_LOG(LogTemp, Display, TEXT("Setting enum property %s to numeric value: %d"), 
                      *PropertyName, ByteValue);
                return true;
            }
            // Handle string enum value
            else if (Value->Type == EJson::String)
            {
                FString EnumValueName = Value->AsString();
                
                // Try to convert numeric string to number first
                if (EnumValueName.IsNumeric())
                {
                    uint8 ByteValue = FCString::Atoi(*EnumValueName);
                    ByteProp->SetPropertyValue(PropertyAddr, ByteValue);
                    
                    UE_LOG(LogTemp, Display, TEXT("Setting enum property %s to numeric string value: %s -> %d"), 
                          *PropertyName, *EnumValueName, ByteValue);
                    return true;
                }
                
                // Handle qualified enum names (e.g., "Player0" or "EAutoReceiveInput::Player0")
                if (EnumValueName.Contains(TEXT("::")))
                {
                    EnumValueName.Split(TEXT("::"), nullptr, &EnumValueName);
                }
                
                int64 EnumValue = EnumDef->GetValueByNameString(EnumValueName);
                if (EnumValue == INDEX_NONE)
                {
                    // Try with full name as fallback
                    EnumValue = EnumDef->GetValueByNameString(Value->AsString());
                }
                
                if (EnumValue != INDEX_NONE)
                {
                    ByteProp->SetPropertyValue(PropertyAddr, static_cast<uint8>(EnumValue));
                    
                    UE_LOG(LogTemp, Display, TEXT("Setting enum property %s to name value: %s -> %lld"), 
                          *PropertyName, *EnumValueName, EnumValue);
                    return true;
                }
                else
                {
                    // Log all possible enum values for debugging
                    UE_LOG(LogTemp, Warning, TEXT("Could not find enum value for '%s'. Available options:"), *EnumValueName);
                    for (int32 i = 0; i < EnumDef->NumEnums(); i++)
                    {
                        UE_LOG(LogTemp, Warning, TEXT("  - %s (value: %d)"), 
                               *EnumDef->GetNameStringByIndex(i), EnumDef->GetValueByIndex(i));
                    }
                    
                    OutErrorMessage = FString::Printf(TEXT("Could not find enum value for '%s'"), *EnumValueName);
                    return false;
                }
            }
        }
        else
        {
            // Regular byte property
            uint8 ByteValue = static_cast<uint8>(Value->AsNumber());
            ByteProp->SetPropertyValue(PropertyAddr, ByteValue);
            return true;
        }
    }
    else if (Property->IsA<FEnumProperty>())
    {
        FEnumProperty* EnumProp = CastField<FEnumProperty>(Property);
        UEnum* EnumDef = EnumProp ? EnumProp->GetEnum() : nullptr;
        FNumericProperty* UnderlyingNumericProp = EnumProp ? EnumProp->GetUnderlyingProperty() : nullptr;
        
        if (EnumDef && UnderlyingNumericProp)
        {
            // Handle numeric value
            if (Value->Type == EJson::Number)
            {
                int64 EnumValue = static_cast<int64>(Value->AsNumber());
                UnderlyingNumericProp->SetIntPropertyValue(PropertyAddr, EnumValue);
                
                UE_LOG(LogTemp, Display, TEXT("Setting enum property %s to numeric value: %lld"), 
                      *PropertyName, EnumValue);
                return true;
            }
            // Handle string enum value
            else if (Value->Type == EJson::String)
            {
                FString EnumValueName = Value->AsString();
                
                // Try to convert numeric string to number first
                if (EnumValueName.IsNumeric())
                {
                    int64 EnumValue = FCString::Atoi64(*EnumValueName);
                    UnderlyingNumericProp->SetIntPropertyValue(PropertyAddr, EnumValue);
                    
                    UE_LOG(LogTemp, Display, TEXT("Setting enum property %s to numeric string value: %s -> %lld"), 
                          *PropertyName, *EnumValueName, EnumValue);
                    return true;
                }
                
                // Handle qualified enum names
                if (EnumValueName.Contains(TEXT("::")))
                {
                    EnumValueName.Split(TEXT("::"), nullptr, &EnumValueName);
                }
                
                int64 EnumValue = EnumDef->GetValueByNameString(EnumValueName);
                if (EnumValue == INDEX_NONE)
                {
                    // Try with full name as fallback
                    EnumValue = EnumDef->GetValueByNameString(Value->AsString());
                }
                
                if (EnumValue != INDEX_NONE)
                {
                    UnderlyingNumericProp->SetIntPropertyValue(PropertyAddr, EnumValue);
                    
                    UE_LOG(LogTemp, Display, TEXT("Setting enum property %s to name value: %s -> %lld"), 
                          *PropertyName, *EnumValueName, EnumValue);
                    return true;
                }
                else
                {
                    // Log all possible enum values for debugging
                    UE_LOG(LogTemp, Warning, TEXT("Could not find enum value for '%s'. Available options:"), *EnumValueName);
                    for (int32 i = 0; i < EnumDef->NumEnums(); i++)
                    {
                        UE_LOG(LogTemp, Warning, TEXT("  - %s (value: %d)"), 
                               *EnumDef->GetNameStringByIndex(i), EnumDef->GetValueByIndex(i));
                    }
                    
                    OutErrorMessage = FString::Printf(TEXT("Could not find enum value for '%s'"), *EnumValueName);
                    return false;
                }
            }
        }
    }
    // IMPORTANT: Check derived classes BEFORE base classes to avoid incorrect type matching
    // FClassProperty and FSoftObjectProperty are derived from FObjectProperty
    else if (FClassProperty* ClassProp = CastField<FClassProperty>(Property))
    {
        // Handle class reference properties (TSubclassOf<T>) - MUST CHECK BEFORE FObjectProperty
        if (Value->Type == EJson::String)
        {
            FString ClassPath = Value->AsString();

            // ★ Handle None/empty/nullptr as null value ★
            if (ClassPath.IsEmpty() ||
                ClassPath.Equals(TEXT("None"), ESearchCase::IgnoreCase) ||
                ClassPath.Equals(TEXT("nullptr"), ESearchCase::IgnoreCase) ||
                ClassPath.Equals(TEXT("null"), ESearchCase::IgnoreCase))
            {
                ClassProp->SetObjectPropertyValue(PropertyAddr, nullptr);
                UE_LOG(LogTemp, Display, TEXT("Set class property %s to null (value: '%s')"), *PropertyName, *ClassPath);
                return true;
            }

            UClass* LoadedClass = nullptr;

            // Method 1: Try LoadClass for C++ classes (e.g., "/Script/Engine.Character")
            LoadedClass = LoadClass<UObject>(nullptr, *ClassPath);

            // Method 2: If LoadClass failed, try loading as Blueprint asset
            if (!LoadedClass)
            {
                UObject* LoadedAsset = UEditorAssetLibrary::LoadAsset(ClassPath);

                if (LoadedAsset)
                {
                    // Check if it's a Blueprint asset
                    UBlueprint* Blueprint = Cast<UBlueprint>(LoadedAsset);
                    if (Blueprint && Blueprint->GeneratedClass)
                    {
                        LoadedClass = Blueprint->GeneratedClass;
                        UE_LOG(LogTemp, Display, TEXT("Loaded Blueprint class: %s -> %s"),
                               *ClassPath, *LoadedClass->GetName());
                    }
                    // Check if it's already a UClass (loaded via different path)
                    else if (UClass* DirectClass = Cast<UClass>(LoadedAsset))
                    {
                        LoadedClass = DirectClass;
                        UE_LOG(LogTemp, Display, TEXT("Loaded class directly: %s"), *ClassPath);
                    }
                }
            }

            // Method 3: Try alternative path format (without .AssetName suffix)
            if (!LoadedClass && !ClassPath.Contains(TEXT(".")))
            {
                FString AssetName = FPaths::GetCleanFilename(ClassPath);
                FString AlternativePath = ClassPath + TEXT(".") + AssetName;

                UObject* LoadedAsset = UEditorAssetLibrary::LoadAsset(AlternativePath);
                if (LoadedAsset)
                {
                    UBlueprint* Blueprint = Cast<UBlueprint>(LoadedAsset);
                    if (Blueprint && Blueprint->GeneratedClass)
                    {
                        LoadedClass = Blueprint->GeneratedClass;
                        UE_LOG(LogTemp, Display, TEXT("Loaded Blueprint class via alternative path: %s -> %s"),
                               *AlternativePath, *LoadedClass->GetName());
                    }
                }
            }

            if (LoadedClass)
            {
                // Verify the class is compatible with the property's meta class
                UClass* MetaClass = ClassProp->MetaClass;
                if (LoadedClass->IsChildOf(MetaClass))
                {
                    ClassProp->SetObjectPropertyValue(PropertyAddr, LoadedClass);
                    UE_LOG(LogTemp, Display, TEXT("Set class property %s to: %s (MetaClass: %s)"),
                           *PropertyName, *LoadedClass->GetName(), *MetaClass->GetName());
                    return true;
                }
                else
                {
                    OutErrorMessage = FString::Printf(
                        TEXT("Class type mismatch for property %s: Expected child of %s, got %s"),
                        *PropertyName,
                        *MetaClass->GetName(),
                        *LoadedClass->GetName()
                    );
                    return false;
                }
            }
            else
            {
                OutErrorMessage = FString::Printf(TEXT("Failed to load class: %s"), *ClassPath);
                return false;
            }
        }
        else if (Value->Type == EJson::Null)
        {
            ClassProp->SetObjectPropertyValue(PropertyAddr, nullptr);
            UE_LOG(LogTemp, Display, TEXT("Set class property %s to null"), *PropertyName);
            return true;
        }
        else
        {
            OutErrorMessage = FString::Printf(
                TEXT("Class property %s requires a string (class path) or null value"),
                *PropertyName
            );
            return false;
        }
    }
    else if (FSoftObjectProperty* SoftObjectProp = CastField<FSoftObjectProperty>(Property))
    {
        // Handle soft object reference properties (TSoftObjectPtr<T>) - CHECK BEFORE FObjectProperty
        if (Value->Type == EJson::String)
        {
            FString AssetPath = Value->AsString();

            // ★ Handle None/empty/nullptr as null value ★
            if (AssetPath.IsEmpty() ||
                AssetPath.Equals(TEXT("None"), ESearchCase::IgnoreCase) ||
                AssetPath.Equals(TEXT("nullptr"), ESearchCase::IgnoreCase) ||
                AssetPath.Equals(TEXT("null"), ESearchCase::IgnoreCase))
            {
                FSoftObjectPtr NullPtr;
                SoftObjectProp->SetPropertyValue(PropertyAddr, NullPtr);
                UE_LOG(LogTemp, Display, TEXT("Set soft object property %s to null (value: '%s')"), *PropertyName, *AssetPath);
                return true;
            }

            // Create soft object path and set it
            FSoftObjectPath TempPath(AssetPath);
            FSoftObjectPtr SoftPtr(TempPath);
            SoftObjectProp->SetPropertyValue(PropertyAddr, SoftPtr);

            UE_LOG(LogTemp, Display, TEXT("Set soft object property %s to: %s"),
                   *PropertyName, *AssetPath);
            return true;
        }
        else if (Value->Type == EJson::Null)
        {
            FSoftObjectPtr NullPtr;
            SoftObjectProp->SetPropertyValue(PropertyAddr, NullPtr);
            UE_LOG(LogTemp, Display, TEXT("Set soft object property %s to null"), *PropertyName);
            return true;
        }
        else
        {
            OutErrorMessage = FString::Printf(
                TEXT("Soft object property %s requires a string (asset path) or null value"),
                *PropertyName
            );
            return false;
        }
    }
    else if (FObjectProperty* ObjectProp = CastField<FObjectProperty>(Property))
    {
        // Handle object reference properties (TObjectPtr<T>) - CHECK LAST (base class)
        if (Value->Type == EJson::String)
        {
            FString AssetPath = Value->AsString();

            // ★ Handle None/empty/nullptr as null value ★
            if (AssetPath.IsEmpty() ||
                AssetPath.Equals(TEXT("None"), ESearchCase::IgnoreCase) ||
                AssetPath.Equals(TEXT("nullptr"), ESearchCase::IgnoreCase) ||
                AssetPath.Equals(TEXT("null"), ESearchCase::IgnoreCase))
            {
                ObjectProp->SetObjectPropertyValue(PropertyAddr, nullptr);
                UE_LOG(LogTemp, Display, TEXT("Set object property %s to null (value: '%s')"), *PropertyName, *AssetPath);
                return true;
            }

            // Try to load the asset
            UObject* LoadedAsset = UEditorAssetLibrary::LoadAsset(AssetPath);

            // If loading failed and path doesn't contain a dot, try alternative format
            if (!LoadedAsset && !AssetPath.Contains(TEXT(".")))
            {
                FString AssetName = FPaths::GetCleanFilename(AssetPath);
                FString AlternativePath = AssetPath + TEXT(".") + AssetName;
                LoadedAsset = UEditorAssetLibrary::LoadAsset(AlternativePath);

                if (LoadedAsset)
                {
                    UE_LOG(LogTemp, Display, TEXT("Loaded asset via alternative path: %s"), *AlternativePath);
                }
            }

            if (LoadedAsset)
            {
                // Verify the loaded asset is compatible with the property's expected class
                UClass* ExpectedClass = ObjectProp->PropertyClass;
                if (LoadedAsset->IsA(ExpectedClass))
                {
                    ObjectProp->SetObjectPropertyValue(PropertyAddr, LoadedAsset);
                    UE_LOG(LogTemp, Display, TEXT("Set object property %s to: %s (Class: %s)"),
                           *PropertyName, *LoadedAsset->GetName(), *ExpectedClass->GetName());
                    return true;
                }
                else
                {
                    OutErrorMessage = FString::Printf(
                        TEXT("Asset type mismatch for property %s: Expected %s, got %s"),
                        *PropertyName,
                        *ExpectedClass->GetName(),
                        *LoadedAsset->GetClass()->GetName()
                    );
                    return false;
                }
            }
            else
            {
                OutErrorMessage = FString::Printf(TEXT("Failed to load asset: %s"), *AssetPath);
                return false;
            }
        }
        else if (Value->Type == EJson::Null)
        {
            ObjectProp->SetObjectPropertyValue(PropertyAddr, nullptr);
            UE_LOG(LogTemp, Display, TEXT("Set object property %s to null"), *PropertyName);
            return true;
        }
        else
        {
            OutErrorMessage = FString::Printf(
                TEXT("Object property %s requires a string (asset path) or null value"),
                *PropertyName
            );
            return false;
        }
    }
    // ============================================
    // FStructProperty handling
    // ============================================
    else if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
    {
        return SetStructPropertyValue(PropertyAddr, StructProp, Value, OutErrorMessage);
    }
    // ============================================
    // FNameProperty handling
    // ============================================
    else if (FNameProperty* NameProp = CastField<FNameProperty>(Property))
    {
        if (Value->Type == EJson::String)
        {
            FName NameValue = FName(*Value->AsString());
            NameProp->SetPropertyValue(PropertyAddr, NameValue);
            UE_LOG(LogTemp, Display, TEXT("Set name property %s to: %s"), *PropertyName, *NameValue.ToString());
            return true;
        }
        else
        {
            OutErrorMessage = FString::Printf(TEXT("Name property %s requires a string value"), *PropertyName);
            return false;
        }
    }
    // ============================================
    // FDoubleProperty handling (UE5)
    // ============================================
    else if (FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Property))
    {
        DoubleProp->SetPropertyValue(PropertyAddr, Value->AsNumber());
        UE_LOG(LogTemp, Display, TEXT("Set double property %s to: %f"), *PropertyName, Value->AsNumber());
        return true;
    }
    // ============================================
    // FMapProperty handling — full TMap overwrite from JSON object
    // e.g. {"StabilityMax": 100, "SIDecayRate": 10}
    // ============================================
    else if (FMapProperty* MapProperty = CastField<FMapProperty>(Property))
    {
        if (Value->Type != EJson::Object)
        {
            OutErrorMessage = FString::Printf(TEXT("TMap property %s requires a JSON object value (e.g. {\"Key\": value})"), *PropertyName);
            return false;
        }

        const TSharedPtr<FJsonObject>& MapJson = Value->AsObject();
        FProperty* KeyProp = MapProperty->KeyProp;
        FProperty* ValueProp = MapProperty->ValueProp;

        // Validate key type is FName or FString
        bool bKeyIsName = CastField<FNameProperty>(KeyProp) != nullptr;
        bool bKeyIsString = CastField<FStrProperty>(KeyProp) != nullptr;
        if (!bKeyIsName && !bKeyIsString)
        {
            OutErrorMessage = FString::Printf(TEXT("TMap key type %s not supported (only FName and FString)"), *KeyProp->GetCPPType());
            return false;
        }

        FScriptMapHelper MapHelper(MapProperty, PropertyAddr);
        MapHelper.EmptyValues();

        int32 EntryCount = 0;
        for (const auto& Pair : MapJson->Values)
        {
            int32 NewIndex = MapHelper.AddDefaultValue_Invalid_NeedsRehash();

            // Set key
            if (bKeyIsName)
            {
                CastField<FNameProperty>(KeyProp)->SetPropertyValue(MapHelper.GetKeyPtr(NewIndex), FName(*Pair.Key));
            }
            else
            {
                CastField<FStrProperty>(KeyProp)->SetPropertyValue(MapHelper.GetKeyPtr(NewIndex), FString(Pair.Key));
            }

            // Set value
            uint8* ValAddr = MapHelper.GetValuePtr(NewIndex);
            const TSharedPtr<FJsonValue>& EntryValue = Pair.Value;

            if (FIntProperty* IntValProp = CastField<FIntProperty>(ValueProp))
            {
                IntValProp->SetPropertyValue(ValAddr, static_cast<int32>(EntryValue->AsNumber()));
            }
            else if (FFloatProperty* FloatValProp = CastField<FFloatProperty>(ValueProp))
            {
                FloatValProp->SetPropertyValue(ValAddr, static_cast<float>(EntryValue->AsNumber()));
            }
            else if (FDoubleProperty* DblValProp = CastField<FDoubleProperty>(ValueProp))
            {
                DblValProp->SetPropertyValue(ValAddr, EntryValue->AsNumber());
            }
            else if (FBoolProperty* BoolValProp = CastField<FBoolProperty>(ValueProp))
            {
                BoolValProp->SetPropertyValue(ValAddr, EntryValue->AsBool());
            }
            else if (FStrProperty* StrValProp = CastField<FStrProperty>(ValueProp))
            {
                StrValProp->SetPropertyValue(ValAddr, EntryValue->AsString());
            }
            else if (FNameProperty* NameValProp = CastField<FNameProperty>(ValueProp))
            {
                NameValProp->SetPropertyValue(ValAddr, FName(*EntryValue->AsString()));
            }
            else
            {
                MapHelper.EmptyValues();
                OutErrorMessage = FString::Printf(TEXT("Unsupported TMap value type: %s"), *ValueProp->GetCPPType());
                return false;
            }
            EntryCount++;
        }

        MapHelper.Rehash();
        UE_LOG(LogTemp, Display, TEXT("Set TMap property %s with %d entries"), *PropertyName, EntryCount);
        return true;
    }

    OutErrorMessage = FString::Printf(TEXT("Unsupported property type: %s for property %s"),
                                    *Property->GetClass()->GetName(), *PropertyName);
    return false;
}

// ============================================
// Parameter Validation utilities
// ============================================

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ValidateRequiredString(
    const TSharedPtr<FJsonObject>& Params, 
    const FString& ParamName, 
    FString& OutValue)
{
    if (!Params.IsValid())
    {
        return CreateErrorResponse(ESpirrowErrorCode::InvalidParams, TEXT("Invalid params object"));
    }
    
    if (!Params->HasField(ParamName))
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::MissingRequiredParam, 
            FString::Printf(TEXT("Missing required parameter: %s"), *ParamName)
        );
    }
    
    if (!Params->TryGetStringField(ParamName, OutValue))
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::InvalidParamType, 
            FString::Printf(TEXT("Parameter '%s' must be a string"), *ParamName)
        );
    }
    
    if (OutValue.IsEmpty())
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::InvalidParamValue, 
            FString::Printf(TEXT("Parameter '%s' cannot be empty"), *ParamName)
        );
    }
    
    return nullptr; // Success - no error
}

void FSpirrowBridgeCommonUtils::GetOptionalString(
    const TSharedPtr<FJsonObject>& Params, 
    const FString& ParamName, 
    FString& OutValue, 
    const FString& DefaultValue)
{
    OutValue = DefaultValue;
    
    if (Params.IsValid() && Params->HasField(ParamName))
    {
        Params->TryGetStringField(ParamName, OutValue);
    }
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ValidateRequiredNumber(
    const TSharedPtr<FJsonObject>& Params, 
    const FString& ParamName, 
    double& OutValue)
{
    if (!Params.IsValid())
    {
        return CreateErrorResponse(ESpirrowErrorCode::InvalidParams, TEXT("Invalid params object"));
    }
    
    if (!Params->HasField(ParamName))
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::MissingRequiredParam, 
            FString::Printf(TEXT("Missing required parameter: %s"), *ParamName)
        );
    }
    
    if (!Params->TryGetNumberField(ParamName, OutValue))
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::InvalidParamType, 
            FString::Printf(TEXT("Parameter '%s' must be a number"), *ParamName)
        );
    }
    
    return nullptr; // Success
}

void FSpirrowBridgeCommonUtils::GetOptionalNumber(
    const TSharedPtr<FJsonObject>& Params, 
    const FString& ParamName, 
    double& OutValue, 
    double DefaultValue)
{
    OutValue = DefaultValue;
    
    if (Params.IsValid() && Params->HasField(ParamName))
    {
        Params->TryGetNumberField(ParamName, OutValue);
    }
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ValidateRequiredBool(
    const TSharedPtr<FJsonObject>& Params, 
    const FString& ParamName, 
    bool& OutValue)
{
    if (!Params.IsValid())
    {
        return CreateErrorResponse(ESpirrowErrorCode::InvalidParams, TEXT("Invalid params object"));
    }
    
    if (!Params->HasField(ParamName))
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::MissingRequiredParam, 
            FString::Printf(TEXT("Missing required parameter: %s"), *ParamName)
        );
    }
    
    if (!Params->TryGetBoolField(ParamName, OutValue))
    {
        return CreateErrorResponse(
            ESpirrowErrorCode::InvalidParamType, 
            FString::Printf(TEXT("Parameter '%s' must be a boolean"), *ParamName)
        );
    }
    
    return nullptr; // Success
}

void FSpirrowBridgeCommonUtils::GetOptionalBool(
    const TSharedPtr<FJsonObject>& Params, 
    const FString& ParamName, 
    bool& OutValue, 
    bool DefaultValue)
{
    OutValue = DefaultValue;
    
    if (Params.IsValid() && Params->HasField(ParamName))
    {
        Params->TryGetBoolField(ParamName, OutValue);
    }
}

// ============================================
// Asset Validation utilities
// ============================================

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ValidateBlueprint(
    const FString& BlueprintName, 
    const FString& Path, 
    UBlueprint*& OutBlueprint)
{
    OutBlueprint = FindBlueprintByName(BlueprintName, Path);
    
    if (!OutBlueprint)
    {
        TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
        Details->SetStringField(TEXT("blueprint_name"), BlueprintName);
        Details->SetStringField(TEXT("path"), Path);
        Details->SetStringField(TEXT("full_path"), FString::Printf(TEXT("%s/%s.%s"), *Path, *BlueprintName, *BlueprintName));
        
        return CreateErrorResponse(
            ESpirrowErrorCode::BlueprintNotFound, 
            FString::Printf(TEXT("Blueprint not found: %s at %s"), *BlueprintName, *Path),
            Details
        );
    }
    
    return nullptr; // Success
}

UClass* FSpirrowBridgeCommonUtils::FindClassByNameAnywhere(const FString& ClassName)
{
    if (ClassName.IsEmpty())
    {
        return nullptr;
    }

    // 1) Direct lookup (handles fully-qualified "/Script/Module.Class")
    if (UClass* Direct = FindObject<UClass>(nullptr, *ClassName))
    {
        return Direct;
    }

    // 2) Try /Script/Engine prefix (many core classes live there)
    if (UClass* Engine = LoadObject<UClass>(nullptr, *(FString(TEXT("/Script/Engine.")) + ClassName)))
    {
        return Engine;
    }

    // 3) Iterate loaded classes; match bare name or standard U/A prefix
    const FString WithU = FString(TEXT("U")) + ClassName;
    const FString WithA = FString(TEXT("A")) + ClassName;
    for (TObjectIterator<UClass> It; It; ++It)
    {
        UClass* C = *It;
        if (!C)
        {
            continue;
        }
        const FString Name = C->GetName();
        if (Name == ClassName || Name == WithU || Name == WithA)
        {
            return C;
        }
    }

    return nullptr;
}

UK2Node_VariableSet* FSpirrowBridgeCommonUtils::SpawnExternalPropertySetNode(
    UEdGraph* Graph,
    UClass* OwnerClass,
    FName PropertyName,
    const FVector2D& NodePos,
    FString& OutError)
{
    if (!Graph)
    {
        OutError = TEXT("Graph is null");
        return nullptr;
    }
    if (!OwnerClass)
    {
        OutError = TEXT("OwnerClass is null");
        return nullptr;
    }

    FProperty* Prop = OwnerClass->FindPropertyByName(PropertyName);
    if (!Prop)
    {
        OutError = FString::Printf(TEXT("Property not found: %s on %s"), *PropertyName.ToString(), *OwnerClass->GetName());
        return nullptr;
    }
    if (!Prop->HasAnyPropertyFlags(CPF_BlueprintVisible))
    {
        OutError = FString::Printf(TEXT("Property %s on %s is not BlueprintVisible"), *PropertyName.ToString(), *OwnerClass->GetName());
        return nullptr;
    }
    if (Prop->HasAnyPropertyFlags(CPF_BlueprintReadOnly))
    {
        OutError = FString::Printf(TEXT("Property %s on %s is BlueprintReadOnly (declare as BlueprintReadWrite to Set from Blueprint)"), *PropertyName.ToString(), *OwnerClass->GetName());
        return nullptr;
    }

    UK2Node_VariableSet* SetNode = NewObject<UK2Node_VariableSet>(Graph);
    if (!SetNode)
    {
        OutError = TEXT("NewObject<UK2Node_VariableSet> returned null");
        return nullptr;
    }
    SetNode->VariableReference.SetExternalMember(PropertyName, OwnerClass);
    SetNode->NodePosX = NodePos.X;
    SetNode->NodePosY = NodePos.Y;
    Graph->AddNode(SetNode, false, false);
    SetNode->CreateNewGuid();
    SetNode->PostPlacedNewNode();
    SetNode->AllocateDefaultPins();
    return SetNode;
}

UK2Node_VariableGet* FSpirrowBridgeCommonUtils::SpawnExternalPropertyGetNode(
    UEdGraph* Graph,
    UClass* OwnerClass,
    FName PropertyName,
    const FVector2D& NodePos,
    FString& OutError)
{
    if (!Graph)
    {
        OutError = TEXT("Graph is null");
        return nullptr;
    }
    if (!OwnerClass)
    {
        OutError = TEXT("OwnerClass is null");
        return nullptr;
    }

    FProperty* Prop = OwnerClass->FindPropertyByName(PropertyName);
    if (!Prop)
    {
        OutError = FString::Printf(TEXT("Property not found: %s on %s"), *PropertyName.ToString(), *OwnerClass->GetName());
        return nullptr;
    }
    if (!Prop->HasAnyPropertyFlags(CPF_BlueprintVisible))
    {
        OutError = FString::Printf(TEXT("Property %s on %s is not BlueprintVisible"), *PropertyName.ToString(), *OwnerClass->GetName());
        return nullptr;
    }

    UK2Node_VariableGet* GetNode = NewObject<UK2Node_VariableGet>(Graph);
    if (!GetNode)
    {
        OutError = TEXT("NewObject<UK2Node_VariableGet> returned null");
        return nullptr;
    }
    GetNode->VariableReference.SetExternalMember(PropertyName, OwnerClass);
    GetNode->NodePosX = NodePos.X;
    GetNode->NodePosY = NodePos.Y;
    Graph->AddNode(GetNode, false, false);
    GetNode->CreateNewGuid();
    GetNode->PostPlacedNewNode();
    GetNode->AllocateDefaultPins();
    return GetNode;
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ResolveTargetBlueprint(
    const TSharedPtr<FJsonObject>& Params,
    UBlueprint*& OutBlueprint)
{
    OutBlueprint = nullptr;

    if (!Params.IsValid())
    {
        return CreateErrorResponse(ESpirrowErrorCode::InvalidParams, TEXT("Invalid params object"));
    }

    FString TargetType;
    GetOptionalString(Params, TEXT("target_type"), TargetType, TEXT("blueprint"));

    if (TargetType.Equals(TEXT("level_blueprint"), ESearchCase::IgnoreCase)
        || TargetType.Equals(TEXT("level"), ESearchCase::IgnoreCase))
    {
        // Level Blueprint path: resolve via UWorld -> PersistentLevel -> LSB
        FString LevelPath;
        Params->TryGetStringField(TEXT("level_path"), LevelPath);

        UWorld* World = nullptr;
        if (LevelPath.IsEmpty())
        {
            if (!GEditor)
            {
                return CreateErrorResponse(
                    ESpirrowErrorCode::SystemError,
                    TEXT("GEditor is not available (target_type=level_blueprint requires editor)"));
            }
            World = GEditor->GetEditorWorldContext().World();
            if (!World)
            {
                return CreateErrorResponse(
                    ESpirrowErrorCode::AssetNotFound,
                    TEXT("No active editor world. Open a level in the editor or provide 'level_path'."));
            }
        }
        else
        {
            // Accept either "/Game/Maps/MyMap" or "/Game/Maps/MyMap.MyMap"
            FString ResolvedPath = LevelPath;
            if (!ResolvedPath.Contains(TEXT(".")))
            {
                FString AssetName;
                FString LeftPart;
                if (ResolvedPath.Split(TEXT("/"), &LeftPart, &AssetName, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
                {
                    ResolvedPath = FString::Printf(TEXT("%s/%s.%s"), *LeftPart, *AssetName, *AssetName);
                }
            }

            World = LoadObject<UWorld>(nullptr, *ResolvedPath);
            if (!World)
            {
                TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
                Details->SetStringField(TEXT("level_path"), LevelPath);
                Details->SetStringField(TEXT("resolved_path"), ResolvedPath);
                return CreateErrorResponse(
                    ESpirrowErrorCode::AssetNotFound,
                    FString::Printf(TEXT("Level (World) not found: %s"), *LevelPath),
                    Details);
            }
        }

        if (!World->PersistentLevel)
        {
            return CreateErrorResponse(
                ESpirrowErrorCode::BlueprintNotFound,
                TEXT("World has no PersistentLevel"));
        }

        ULevelScriptBlueprint* LSB = World->PersistentLevel->GetLevelScriptBlueprint(false);
        if (!LSB)
        {
            // Create the LSB if it doesn't exist yet
            LSB = World->PersistentLevel->GetLevelScriptBlueprint(true);
        }
        if (!LSB)
        {
            return CreateErrorResponse(
                ESpirrowErrorCode::BlueprintNotFound,
                TEXT("Failed to get Level Script Blueprint for the persistent level"));
        }

        OutBlueprint = LSB;
        return nullptr;
    }

    // Fallback: standard name+path resolution (preserves legacy behavior)
    FString BlueprintName;
    if (auto Error = ValidateRequiredString(Params, TEXT("blueprint_name"), BlueprintName))
    {
        return Error;
    }
    FString Path;
    GetOptionalString(Params, TEXT("path"), Path, TEXT("/Game/Blueprints"));
    return ValidateBlueprint(BlueprintName, Path, OutBlueprint);
}

TSharedPtr<FJsonObject> FSpirrowBridgeCommonUtils::ValidateWidgetBlueprint(
    const FString& WidgetName, 
    const FString& Path, 
    UWidgetBlueprint*& OutWidget)
{
    // Normalize path
    FString NormalizedPath = Path;
    if (!NormalizedPath.EndsWith(TEXT("/")))
    {
        NormalizedPath += TEXT("/");
    }
    
    FString AssetPath = FString::Printf(TEXT("%s%s.%s"), *NormalizedPath, *WidgetName, *WidgetName);
    OutWidget = LoadObject<UWidgetBlueprint>(nullptr, *AssetPath);
    
    if (!OutWidget)
    {
        TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
        Details->SetStringField(TEXT("widget_name"), WidgetName);
        Details->SetStringField(TEXT("path"), Path);
        Details->SetStringField(TEXT("full_path"), AssetPath);
        
        return CreateErrorResponse(
            ESpirrowErrorCode::WidgetNotFound, 
            FString::Printf(TEXT("Widget Blueprint not found: %s at %s"), *WidgetName, *Path),
            Details
        );
    }
    
    return nullptr; // Success
}

bool FSpirrowBridgeCommonUtils::IsValidAssetPath(const FString& Path, FString& OutErrorMessage)
{
    if (Path.IsEmpty())
    {
        OutErrorMessage = TEXT("Asset path cannot be empty");
        return false;
    }
    
    if (!Path.StartsWith(TEXT("/Game/")) && !Path.StartsWith(TEXT("/Engine/")))
    {
        OutErrorMessage = FString::Printf(TEXT("Asset path must start with /Game/ or /Engine/: %s"), *Path);
        return false;
    }
    
    // Check for invalid characters
    if (Path.Contains(TEXT("..")) || Path.Contains(TEXT("//")) || Path.Contains(TEXT(" ")))
    {
        OutErrorMessage = FString::Printf(TEXT("Asset path contains invalid characters: %s"), *Path);
        return false;
    }
    
    return true;
}

// ============================================
// Additional JSON Array utilities
// ============================================

FLinearColor FSpirrowBridgeCommonUtils::GetLinearColorFromJson(
    const TSharedPtr<FJsonObject>& JsonObject, 
    const FString& FieldName, 
    const FLinearColor& DefaultValue)
{
    if (!JsonObject->HasField(FieldName))
    {
        return DefaultValue;
    }
    
    const TArray<TSharedPtr<FJsonValue>>* JsonArray;
    if (JsonObject->TryGetArrayField(FieldName, JsonArray) && JsonArray->Num() >= 3)
    {
        float R = (float)(*JsonArray)[0]->AsNumber();
        float G = (float)(*JsonArray)[1]->AsNumber();
        float B = (float)(*JsonArray)[2]->AsNumber();
        float A = JsonArray->Num() >= 4 ? (float)(*JsonArray)[3]->AsNumber() : 1.0f;
        return FLinearColor(R, G, B, A);
    }
    
    return DefaultValue;
}

// ============================================
// Logging utilities
// ============================================

// Define log category at top of file or in module
DEFINE_LOG_CATEGORY_STATIC(LogSpirrowBridge, Log, All);

void FSpirrowBridgeCommonUtils::LogCommandError(const FString& CommandName, const FString& Message)
{
    UE_LOG(LogSpirrowBridge, Error, TEXT("[%s] %s"), *CommandName, *Message);
}

void FSpirrowBridgeCommonUtils::LogCommandWarning(const FString& CommandName, const FString& Message)
{
    UE_LOG(LogSpirrowBridge, Warning, TEXT("[%s] %s"), *CommandName, *Message);
}

void FSpirrowBridgeCommonUtils::LogCommandInfo(const FString& CommandName, const FString& Message)
{
    UE_LOG(LogSpirrowBridge, Display, TEXT("[%s] %s"), *CommandName, *Message);
}

// ============================================
// Struct Property utilities
// ============================================

bool FSpirrowBridgeCommonUtils::SetStructPropertyValue(void* StructAddr, FStructProperty* StructProp,
                                                       const TSharedPtr<FJsonValue>& Value, FString& OutErrorMessage)
{
    if (!StructAddr || !StructProp)
    {
        OutErrorMessage = TEXT("Invalid struct address or property");
        return false;
    }

    UScriptStruct* ScriptStruct = StructProp->Struct;
    if (!ScriptStruct)
    {
        OutErrorMessage = TEXT("Invalid script struct");
        return false;
    }

    FString StructName = ScriptStruct->GetName();
    UE_LOG(LogTemp, Display, TEXT("SetStructPropertyValue: Processing struct type '%s'"), *StructName);

    // ============================================
    // String input — try ImportText_Direct first (UE text format e.g. "(X=1,Y=0,Z=0)")
    // Skipped for FBlackboardKeySelector which has custom string semantics handled below.
    // ============================================
    if (Value->Type == EJson::String && StructName != TEXT("BlackboardKeySelector"))
    {
        if (StructProp->ImportText_Direct(*Value->AsString(), StructAddr, nullptr, PPF_None))
        {
            UE_LOG(LogTemp, Display, TEXT("Set struct '%s' via ImportText_Direct from string"), *StructName);
            return true;
        }
        // Fall through — let named handlers / generic try if ImportText_Direct didn't claim it
    }

    // ============================================
    // Handle FBlackboardKeySelector (BehaviorTree)
    // ============================================
    if (StructName == TEXT("BlackboardKeySelector"))
    {
        FBlackboardKeySelector* KeySelector = static_cast<FBlackboardKeySelector*>(StructAddr);
        
        // Handle string input: just set SelectedKeyName
        if (Value->Type == EJson::String)
        {
            KeySelector->SelectedKeyName = FName(*Value->AsString());
            UE_LOG(LogTemp, Display, TEXT("Set FBlackboardKeySelector.SelectedKeyName to: %s"), 
                   *KeySelector->SelectedKeyName.ToString());
            return true;
        }
        // Handle object input: parse SelectedKeyName field
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            
            // SelectedKeyName (required)
            if (JsonObj->HasField(TEXT("SelectedKeyName")))
            {
                FString KeyName;
                if (JsonObj->TryGetStringField(TEXT("SelectedKeyName"), KeyName))
                {
                    KeySelector->SelectedKeyName = FName(*KeyName);
                    UE_LOG(LogTemp, Display, TEXT("Set FBlackboardKeySelector.SelectedKeyName to: %s"), *KeyName);
                }
            }
            
            return true;
        }
        else
        {
            OutErrorMessage = TEXT("FBlackboardKeySelector requires a string or object with SelectedKeyName");
            return false;
        }
    }
    // ============================================
    // Handle FVector
    // ============================================
    else if (StructName == TEXT("Vector"))
    {
        FVector* VectorPtr = static_cast<FVector*>(StructAddr);
        
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
            if (JsonArray.Num() >= 3)
            {
                VectorPtr->X = JsonArray[0]->AsNumber();
                VectorPtr->Y = JsonArray[1]->AsNumber();
                VectorPtr->Z = JsonArray[2]->AsNumber();
                UE_LOG(LogTemp, Display, TEXT("Set FVector to: (%f, %f, %f)"), VectorPtr->X, VectorPtr->Y, VectorPtr->Z);
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("X"))) VectorPtr->X = JsonObj->GetNumberField(TEXT("X"));
            if (JsonObj->HasField(TEXT("Y"))) VectorPtr->Y = JsonObj->GetNumberField(TEXT("Y"));
            if (JsonObj->HasField(TEXT("Z"))) VectorPtr->Z = JsonObj->GetNumberField(TEXT("Z"));
            UE_LOG(LogTemp, Display, TEXT("Set FVector to: (%f, %f, %f)"), VectorPtr->X, VectorPtr->Y, VectorPtr->Z);
            return true;
        }
        OutErrorMessage = TEXT("FVector requires an array [X, Y, Z] or object {X, Y, Z}");
        return false;
    }
    // ============================================
    // Handle FIntVector
    // ============================================
    else if (StructName == TEXT("IntVector"))
    {
        FIntVector* IntVecPtr = static_cast<FIntVector*>(StructAddr);
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
            if (Arr.Num() >= 3)
            {
                IntVecPtr->X = static_cast<int32>(Arr[0]->AsNumber());
                IntVecPtr->Y = static_cast<int32>(Arr[1]->AsNumber());
                IntVecPtr->Z = static_cast<int32>(Arr[2]->AsNumber());
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& Obj = Value->AsObject();
            if (Obj->HasField(TEXT("X"))) IntVecPtr->X = static_cast<int32>(Obj->GetNumberField(TEXT("X")));
            if (Obj->HasField(TEXT("Y"))) IntVecPtr->Y = static_cast<int32>(Obj->GetNumberField(TEXT("Y")));
            if (Obj->HasField(TEXT("Z"))) IntVecPtr->Z = static_cast<int32>(Obj->GetNumberField(TEXT("Z")));
            return true;
        }
        OutErrorMessage = TEXT("FIntVector requires array [X,Y,Z] or object {X,Y,Z}");
        return false;
    }
    // ============================================
    // Handle FIntPoint
    // ============================================
    else if (StructName == TEXT("IntPoint"))
    {
        FIntPoint* IntPtPtr = static_cast<FIntPoint*>(StructAddr);
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
            if (Arr.Num() >= 2)
            {
                IntPtPtr->X = static_cast<int32>(Arr[0]->AsNumber());
                IntPtPtr->Y = static_cast<int32>(Arr[1]->AsNumber());
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& Obj = Value->AsObject();
            if (Obj->HasField(TEXT("X"))) IntPtPtr->X = static_cast<int32>(Obj->GetNumberField(TEXT("X")));
            if (Obj->HasField(TEXT("Y"))) IntPtPtr->Y = static_cast<int32>(Obj->GetNumberField(TEXT("Y")));
            return true;
        }
        OutErrorMessage = TEXT("FIntPoint requires array [X,Y] or object {X,Y}");
        return false;
    }
    // ============================================
    // Handle FVector2D
    // ============================================
    else if (StructName == TEXT("Vector2D"))
    {
        FVector2D* Vector2DPtr = static_cast<FVector2D*>(StructAddr);
        
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
            if (JsonArray.Num() >= 2)
            {
                Vector2DPtr->X = JsonArray[0]->AsNumber();
                Vector2DPtr->Y = JsonArray[1]->AsNumber();
                UE_LOG(LogTemp, Display, TEXT("Set FVector2D to: (%f, %f)"), Vector2DPtr->X, Vector2DPtr->Y);
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("X"))) Vector2DPtr->X = JsonObj->GetNumberField(TEXT("X"));
            if (JsonObj->HasField(TEXT("Y"))) Vector2DPtr->Y = JsonObj->GetNumberField(TEXT("Y"));
            UE_LOG(LogTemp, Display, TEXT("Set FVector2D to: (%f, %f)"), Vector2DPtr->X, Vector2DPtr->Y);
            return true;
        }
        OutErrorMessage = TEXT("FVector2D requires an array [X, Y] or object {X, Y}");
        return false;
    }
    // ============================================
    // Handle FRotator
    // ============================================
    else if (StructName == TEXT("Rotator"))
    {
        FRotator* RotatorPtr = static_cast<FRotator*>(StructAddr);
        
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
            if (JsonArray.Num() >= 3)
            {
                RotatorPtr->Pitch = JsonArray[0]->AsNumber();
                RotatorPtr->Yaw = JsonArray[1]->AsNumber();
                RotatorPtr->Roll = JsonArray[2]->AsNumber();
                UE_LOG(LogTemp, Display, TEXT("Set FRotator to: (Pitch=%f, Yaw=%f, Roll=%f)"), 
                       RotatorPtr->Pitch, RotatorPtr->Yaw, RotatorPtr->Roll);
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("Pitch"))) RotatorPtr->Pitch = JsonObj->GetNumberField(TEXT("Pitch"));
            if (JsonObj->HasField(TEXT("Yaw"))) RotatorPtr->Yaw = JsonObj->GetNumberField(TEXT("Yaw"));
            if (JsonObj->HasField(TEXT("Roll"))) RotatorPtr->Roll = JsonObj->GetNumberField(TEXT("Roll"));
            UE_LOG(LogTemp, Display, TEXT("Set FRotator to: (Pitch=%f, Yaw=%f, Roll=%f)"), 
                   RotatorPtr->Pitch, RotatorPtr->Yaw, RotatorPtr->Roll);
            return true;
        }
        OutErrorMessage = TEXT("FRotator requires an array [Pitch, Yaw, Roll] or object {Pitch, Yaw, Roll}");
        return false;
    }
    // ============================================
    // Handle FLinearColor
    // ============================================
    else if (StructName == TEXT("LinearColor"))
    {
        FLinearColor* ColorPtr = static_cast<FLinearColor*>(StructAddr);
        
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
            if (JsonArray.Num() >= 3)
            {
                ColorPtr->R = JsonArray[0]->AsNumber();
                ColorPtr->G = JsonArray[1]->AsNumber();
                ColorPtr->B = JsonArray[2]->AsNumber();
                ColorPtr->A = JsonArray.Num() >= 4 ? JsonArray[3]->AsNumber() : 1.0f;
                UE_LOG(LogTemp, Display, TEXT("Set FLinearColor to: (R=%f, G=%f, B=%f, A=%f)"), 
                       ColorPtr->R, ColorPtr->G, ColorPtr->B, ColorPtr->A);
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("R"))) ColorPtr->R = JsonObj->GetNumberField(TEXT("R"));
            if (JsonObj->HasField(TEXT("G"))) ColorPtr->G = JsonObj->GetNumberField(TEXT("G"));
            if (JsonObj->HasField(TEXT("B"))) ColorPtr->B = JsonObj->GetNumberField(TEXT("B"));
            if (JsonObj->HasField(TEXT("A"))) ColorPtr->A = JsonObj->GetNumberField(TEXT("A"));
            UE_LOG(LogTemp, Display, TEXT("Set FLinearColor to: (R=%f, G=%f, B=%f, A=%f)"), 
                   ColorPtr->R, ColorPtr->G, ColorPtr->B, ColorPtr->A);
            return true;
        }
        OutErrorMessage = TEXT("FLinearColor requires an array [R, G, B, A] or object {R, G, B, A}");
        return false;
    }
    // ============================================
    // Handle FColor
    // ============================================
    else if (StructName == TEXT("Color"))
    {
        FColor* ColorPtr = static_cast<FColor*>(StructAddr);
        
        if (Value->Type == EJson::Array)
        {
            const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
            if (JsonArray.Num() >= 3)
            {
                ColorPtr->R = static_cast<uint8>(JsonArray[0]->AsNumber());
                ColorPtr->G = static_cast<uint8>(JsonArray[1]->AsNumber());
                ColorPtr->B = static_cast<uint8>(JsonArray[2]->AsNumber());
                ColorPtr->A = JsonArray.Num() >= 4 ? static_cast<uint8>(JsonArray[3]->AsNumber()) : 255;
                UE_LOG(LogTemp, Display, TEXT("Set FColor to: (R=%d, G=%d, B=%d, A=%d)"), 
                       ColorPtr->R, ColorPtr->G, ColorPtr->B, ColorPtr->A);
                return true;
            }
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("R"))) ColorPtr->R = static_cast<uint8>(JsonObj->GetNumberField(TEXT("R")));
            if (JsonObj->HasField(TEXT("G"))) ColorPtr->G = static_cast<uint8>(JsonObj->GetNumberField(TEXT("G")));
            if (JsonObj->HasField(TEXT("B"))) ColorPtr->B = static_cast<uint8>(JsonObj->GetNumberField(TEXT("B")));
            if (JsonObj->HasField(TEXT("A"))) ColorPtr->A = static_cast<uint8>(JsonObj->GetNumberField(TEXT("A")));
            UE_LOG(LogTemp, Display, TEXT("Set FColor to: (R=%d, G=%d, B=%d, A=%d)"), 
                   ColorPtr->R, ColorPtr->G, ColorPtr->B, ColorPtr->A);
            return true;
        }
        OutErrorMessage = TEXT("FColor requires an array [R, G, B, A] (0-255) or object {R, G, B, A}");
        return false;
    }
    // ============================================
    // Handle FAIDataProviderFloatValue (EQS scoring)
    // ============================================
    else if (StructName == TEXT("AIDataProviderFloatValue"))
    {
        FAIDataProviderFloatValue* DataProviderPtr = static_cast<FAIDataProviderFloatValue*>(StructAddr);
        
        if (Value->Type == EJson::Number)
        {
            DataProviderPtr->DefaultValue = Value->AsNumber();
            UE_LOG(LogTemp, Display, TEXT("Set FAIDataProviderFloatValue.DefaultValue to: %f"), 
                   DataProviderPtr->DefaultValue);
            return true;
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("DefaultValue")))
            {
                DataProviderPtr->DefaultValue = JsonObj->GetNumberField(TEXT("DefaultValue"));
            }
            else if (JsonObj->HasField(TEXT("Value")))
            {
                DataProviderPtr->DefaultValue = JsonObj->GetNumberField(TEXT("Value"));
            }
            UE_LOG(LogTemp, Display, TEXT("Set FAIDataProviderFloatValue.DefaultValue to: %f"), 
                   DataProviderPtr->DefaultValue);
            return true;
        }
        OutErrorMessage = TEXT("FAIDataProviderFloatValue requires a number or object with DefaultValue");
        return false;
    }
    // ============================================
    // Handle FAIDataProviderIntValue
    // ============================================
    else if (StructName == TEXT("AIDataProviderIntValue"))
    {
        FAIDataProviderIntValue* DataProviderPtr = static_cast<FAIDataProviderIntValue*>(StructAddr);
        
        if (Value->Type == EJson::Number)
        {
            DataProviderPtr->DefaultValue = static_cast<int32>(Value->AsNumber());
            UE_LOG(LogTemp, Display, TEXT("Set FAIDataProviderIntValue.DefaultValue to: %d"), 
                   DataProviderPtr->DefaultValue);
            return true;
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("DefaultValue")))
            {
                DataProviderPtr->DefaultValue = static_cast<int32>(JsonObj->GetNumberField(TEXT("DefaultValue")));
            }
            else if (JsonObj->HasField(TEXT("Value")))
            {
                DataProviderPtr->DefaultValue = static_cast<int32>(JsonObj->GetNumberField(TEXT("Value")));
            }
            UE_LOG(LogTemp, Display, TEXT("Set FAIDataProviderIntValue.DefaultValue to: %d"), 
                   DataProviderPtr->DefaultValue);
            return true;
        }
        OutErrorMessage = TEXT("FAIDataProviderIntValue requires a number or object with DefaultValue");
        return false;
    }
    // ============================================
    // Handle FAIDataProviderBoolValue
    // ============================================
    else if (StructName == TEXT("AIDataProviderBoolValue"))
    {
        FAIDataProviderBoolValue* DataProviderPtr = static_cast<FAIDataProviderBoolValue*>(StructAddr);
        
        if (Value->Type == EJson::Boolean)
        {
            DataProviderPtr->DefaultValue = Value->AsBool();
            UE_LOG(LogTemp, Display, TEXT("Set FAIDataProviderBoolValue.DefaultValue to: %s"), 
                   DataProviderPtr->DefaultValue ? TEXT("true") : TEXT("false"));
            return true;
        }
        else if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            if (JsonObj->HasField(TEXT("DefaultValue")))
            {
                DataProviderPtr->DefaultValue = JsonObj->GetBoolField(TEXT("DefaultValue"));
            }
            else if (JsonObj->HasField(TEXT("Value")))
            {
                DataProviderPtr->DefaultValue = JsonObj->GetBoolField(TEXT("Value"));
            }
            UE_LOG(LogTemp, Display, TEXT("Set FAIDataProviderBoolValue.DefaultValue to: %s"), 
                   DataProviderPtr->DefaultValue ? TEXT("true") : TEXT("false"));
            return true;
        }
        OutErrorMessage = TEXT("FAIDataProviderBoolValue requires a boolean or object with DefaultValue");
        return false;
    }
    // ============================================
    // Handle FTransform
    // ============================================
    else if (StructName == TEXT("Transform"))
    {
        FTransform* TransformPtr = static_cast<FTransform*>(StructAddr);
        
        if (Value->Type == EJson::Object)
        {
            const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
            
            // Location
            if (JsonObj->HasField(TEXT("Location")) || JsonObj->HasField(TEXT("Translation")))
            {
                const TSharedPtr<FJsonValue>& LocValue = JsonObj->HasField(TEXT("Location")) 
                    ? JsonObj->TryGetField(TEXT("Location")) 
                    : JsonObj->TryGetField(TEXT("Translation"));
                if (LocValue->Type == EJson::Array)
                {
                    const TArray<TSharedPtr<FJsonValue>>& LocArray = LocValue->AsArray();
                    if (LocArray.Num() >= 3)
                    {
                        TransformPtr->SetLocation(FVector(
                            LocArray[0]->AsNumber(), LocArray[1]->AsNumber(), LocArray[2]->AsNumber()));
                    }
                }
            }
            
            // Rotation
            if (JsonObj->HasField(TEXT("Rotation")))
            {
                const TSharedPtr<FJsonValue>& RotValue = JsonObj->TryGetField(TEXT("Rotation"));
                if (RotValue->Type == EJson::Array)
                {
                    const TArray<TSharedPtr<FJsonValue>>& RotArray = RotValue->AsArray();
                    if (RotArray.Num() >= 3)
                    {
                        TransformPtr->SetRotation(FQuat(FRotator(
                            RotArray[0]->AsNumber(), RotArray[1]->AsNumber(), RotArray[2]->AsNumber())));
                    }
                }
            }
            
            // Scale
            if (JsonObj->HasField(TEXT("Scale")) || JsonObj->HasField(TEXT("Scale3D")))
            {
                const TSharedPtr<FJsonValue>& ScaleValue = JsonObj->HasField(TEXT("Scale")) 
                    ? JsonObj->TryGetField(TEXT("Scale")) 
                    : JsonObj->TryGetField(TEXT("Scale3D"));
                if (ScaleValue->Type == EJson::Array)
                {
                    const TArray<TSharedPtr<FJsonValue>>& ScaleArray = ScaleValue->AsArray();
                    if (ScaleArray.Num() >= 3)
                    {
                        TransformPtr->SetScale3D(FVector(
                            ScaleArray[0]->AsNumber(), ScaleArray[1]->AsNumber(), ScaleArray[2]->AsNumber()));
                    }
                }
            }
            
            UE_LOG(LogTemp, Display, TEXT("Set FTransform"));
            return true;
        }
        OutErrorMessage = TEXT("FTransform requires an object with Location/Rotation/Scale arrays");
        return false;
    }
    // ============================================
    // Generic struct handling via reflection (fallback)
    // ============================================
    else if (Value->Type == EJson::Object)
    {
        const TSharedPtr<FJsonObject>& JsonObj = Value->AsObject();
        
        UE_LOG(LogTemp, Display, TEXT("Attempting generic struct handling for '%s'"), *StructName);
        
        // Iterate through JSON fields and set corresponding struct properties
        bool bSuccess = true;
        for (const auto& Pair : JsonObj->Values)
        {
            FString FieldError;
            if (!SetStructFieldValue(StructAddr, ScriptStruct, FString(Pair.Key), Pair.Value, FieldError))
            {
                UE_LOG(LogTemp, Warning, TEXT("Failed to set struct field '%s': %s"), *Pair.Key, *FieldError);
                // Continue trying other fields, but mark as partial success
            }
        }
        
        return bSuccess;
    }

    // ============================================
    // Final fallback — try ImportText_Direct on any remaining input
    // (handles non-named structs with array/object input that don't match named cases)
    // ============================================
    if (Value->Type == EJson::String)
    {
        if (StructProp->ImportText_Direct(*Value->AsString(), StructAddr, nullptr, PPF_None))
        {
            return true;
        }
    }

    OutErrorMessage = FString::Printf(TEXT("Struct type '%s' requires a JSON object for field mapping"), *StructName);
    return false;
}

bool FSpirrowBridgeCommonUtils::SetStructFieldValue(void* StructAddr, UScriptStruct* ScriptStruct,
                                                    const FString& FieldName, const TSharedPtr<FJsonValue>& Value,
                                                    FString& OutErrorMessage)
{
    if (!StructAddr || !ScriptStruct)
    {
        OutErrorMessage = TEXT("Invalid struct address or script struct");
        return false;
    }

    // Find the property in the struct
    FProperty* Property = ScriptStruct->FindPropertyByName(*FieldName);
    if (!Property)
    {
        OutErrorMessage = FString::Printf(TEXT("Field '%s' not found in struct '%s'"), *FieldName, *ScriptStruct->GetName());
        return false;
    }

    void* PropertyAddr = Property->ContainerPtrToValuePtr<void>(StructAddr);
    return SetPropertyValueAtAddress(Property, PropertyAddr, Value, OutErrorMessage);
}

bool FSpirrowBridgeCommonUtils::SetPropertyValueAtAddress(FProperty* Property, void* PropertyAddr,
                                                          const TSharedPtr<FJsonValue>& Value,
                                                          FString& OutErrorMessage)
{
    return SpirrowBridgePrimitives::SetPropertyValueAtAddress(Property, PropertyAddr, Value, OutErrorMessage);
}

bool SpirrowBridgePrimitives::SetPropertyValueAtAddress(FProperty* Property, void* PropertyAddr,
                                                       const TSharedPtr<FJsonValue>& Value,
                                                       FString& OutErrorMessage)
{
    if (!Property || !PropertyAddr || !Value.IsValid())
    {
        OutErrorMessage = TEXT("Invalid property, address, or JSON value");
        return false;
    }

    // ============================================
    // FBoolProperty
    // ============================================
    if (FBoolProperty* BoolProp = CastField<FBoolProperty>(Property))
    {
        BoolProp->SetPropertyValue(PropertyAddr,
            Value->Type == EJson::Boolean ? Value->AsBool() :
            Value->Type == EJson::Number ? (Value->AsNumber() != 0.0) :
            Value->AsString().ToBool());
        return true;
    }
    // ============================================
    // Numeric properties (Int/UInt/Float/Double, including Int64/UInt64)
    // ============================================
    if (FByteProperty* ByteProp = CastField<FByteProperty>(Property))
    {
        UEnum* EnumDef = ByteProp->GetIntPropertyEnum();
        if (EnumDef && Value->Type == EJson::String)
        {
            FString EnumStr = Value->AsString();
            if (EnumStr.Contains(TEXT("::"))) EnumStr.Split(TEXT("::"), nullptr, &EnumStr);
            int64 EnumVal = EnumDef->GetValueByNameString(EnumStr);
            if (EnumVal == INDEX_NONE) EnumVal = EnumDef->GetValueByNameString(Value->AsString());
            if (EnumVal == INDEX_NONE)
            {
                OutErrorMessage = FString::Printf(TEXT("Unknown enum value '%s' for %s"),
                    *Value->AsString(), *EnumDef->GetName());
                return false;
            }
            ByteProp->SetPropertyValue(PropertyAddr, static_cast<uint8>(EnumVal));
            return true;
        }
        ByteProp->SetPropertyValue(PropertyAddr, static_cast<uint8>(Value->AsNumber()));
        return true;
    }
    if (FEnumProperty* EnumProp = CastField<FEnumProperty>(Property))
    {
        UEnum* EnumDef = EnumProp->GetEnum();
        FNumericProperty* Underlying = EnumProp->GetUnderlyingProperty();
        if (!EnumDef || !Underlying)
        {
            OutErrorMessage = FString::Printf(TEXT("Invalid enum metadata for %s"), *Property->GetName());
            return false;
        }
        if (Value->Type == EJson::String)
        {
            FString EnumStr = Value->AsString();
            if (EnumStr.IsNumeric())
            {
                Underlying->SetIntPropertyValue(PropertyAddr, FCString::Atoi64(*EnumStr));
                return true;
            }
            if (EnumStr.Contains(TEXT("::"))) EnumStr.Split(TEXT("::"), nullptr, &EnumStr);
            int64 EnumVal = EnumDef->GetValueByNameString(EnumStr);
            if (EnumVal == INDEX_NONE) EnumVal = EnumDef->GetValueByNameString(Value->AsString());
            if (EnumVal == INDEX_NONE)
            {
                OutErrorMessage = FString::Printf(TEXT("Unknown enum value '%s' for %s"),
                    *Value->AsString(), *EnumDef->GetName());
                return false;
            }
            Underlying->SetIntPropertyValue(PropertyAddr, EnumVal);
            return true;
        }
        Underlying->SetIntPropertyValue(PropertyAddr, static_cast<int64>(Value->AsNumber()));
        return true;
    }
    if (FNumericProperty* NumericProp = CastField<FNumericProperty>(Property))
    {
        // Covers Int8/16/32/64, UInt8/16/32/64, Float, Double (those not handled above)
        if (NumericProp->IsFloatingPoint())
        {
            NumericProp->SetFloatingPointPropertyValue(PropertyAddr, Value->AsNumber());
        }
        else
        {
            NumericProp->SetIntPropertyValue(PropertyAddr, static_cast<int64>(Value->AsNumber()));
        }
        return true;
    }
    // ============================================
    // String / Name / Text
    // ============================================
    if (FStrProperty* StrProp = CastField<FStrProperty>(Property))
    {
        StrProp->SetPropertyValue(PropertyAddr, Value->AsString());
        return true;
    }
    if (FNameProperty* NameProp = CastField<FNameProperty>(Property))
    {
        NameProp->SetPropertyValue(PropertyAddr, FName(*Value->AsString()));
        return true;
    }
    if (FTextProperty* TextProp = CastField<FTextProperty>(Property))
    {
        TextProp->SetPropertyValue(PropertyAddr, FText::FromString(Value->AsString()));
        return true;
    }
    // ============================================
    // Object refs — check derived (Class/SoftObject) BEFORE base (Object)
    // ============================================
    if (FClassProperty* ClassProp = CastField<FClassProperty>(Property))
    {
        if (Value->Type == EJson::Null)
        {
            ClassProp->SetObjectPropertyValue(PropertyAddr, nullptr);
            return true;
        }
        if (Value->Type != EJson::String)
        {
            OutErrorMessage = FString::Printf(TEXT("Class property %s requires string class path or null"), *Property->GetName());
            return false;
        }
        FString ClassPath = Value->AsString();
        if (ClassPath.IsEmpty() || ClassPath.Equals(TEXT("None"), ESearchCase::IgnoreCase) ||
            ClassPath.Equals(TEXT("null"), ESearchCase::IgnoreCase) ||
            ClassPath.Equals(TEXT("nullptr"), ESearchCase::IgnoreCase))
        {
            ClassProp->SetObjectPropertyValue(PropertyAddr, nullptr);
            return true;
        }
        UClass* LoadedClass = LoadClass<UObject>(nullptr, *ClassPath);
        if (!LoadedClass)
        {
            UObject* AssetObj = UEditorAssetLibrary::LoadAsset(ClassPath);
            if (UBlueprint* BP = Cast<UBlueprint>(AssetObj))
            {
                LoadedClass = BP->GeneratedClass;
            }
            else if (UClass* DirectClass = Cast<UClass>(AssetObj))
            {
                LoadedClass = DirectClass;
            }
        }
        if (!LoadedClass && !ClassPath.Contains(TEXT(".")))
        {
            FString AssetName = FPaths::GetCleanFilename(ClassPath);
            FString AltPath = ClassPath + TEXT(".") + AssetName;
            UObject* AssetObj = UEditorAssetLibrary::LoadAsset(AltPath);
            if (UBlueprint* BP = Cast<UBlueprint>(AssetObj))
            {
                LoadedClass = BP->GeneratedClass;
            }
        }
        if (!LoadedClass)
        {
            OutErrorMessage = FString::Printf(TEXT("Failed to load class for %s: %s"), *Property->GetName(), *ClassPath);
            return false;
        }
        if (!LoadedClass->IsChildOf(ClassProp->MetaClass))
        {
            OutErrorMessage = FString::Printf(TEXT("Class %s is not a child of expected MetaClass %s"),
                *LoadedClass->GetName(), *ClassProp->MetaClass->GetName());
            return false;
        }
        ClassProp->SetObjectPropertyValue(PropertyAddr, LoadedClass);
        return true;
    }
    if (FSoftObjectProperty* SoftObjProp = CastField<FSoftObjectProperty>(Property))
    {
        if (Value->Type == EJson::Null)
        {
            SoftObjProp->SetPropertyValue(PropertyAddr, FSoftObjectPtr());
            return true;
        }
        if (Value->Type != EJson::String)
        {
            OutErrorMessage = FString::Printf(TEXT("Soft object property %s requires string asset path or null"), *Property->GetName());
            return false;
        }
        FString AssetPath = Value->AsString();
        if (AssetPath.IsEmpty() || AssetPath.Equals(TEXT("None"), ESearchCase::IgnoreCase) ||
            AssetPath.Equals(TEXT("null"), ESearchCase::IgnoreCase) ||
            AssetPath.Equals(TEXT("nullptr"), ESearchCase::IgnoreCase))
        {
            SoftObjProp->SetPropertyValue(PropertyAddr, FSoftObjectPtr());
            return true;
        }
        SoftObjProp->SetPropertyValue(PropertyAddr, FSoftObjectPtr(FSoftObjectPath(AssetPath)));
        return true;
    }
    if (FObjectProperty* ObjectProp = CastField<FObjectProperty>(Property))
    {
        if (Value->Type == EJson::Null)
        {
            ObjectProp->SetObjectPropertyValue(PropertyAddr, nullptr);
            return true;
        }
        if (Value->Type != EJson::String)
        {
            OutErrorMessage = FString::Printf(TEXT("Object property %s requires string asset path or null"), *Property->GetName());
            return false;
        }
        FString AssetPath = Value->AsString();
        if (AssetPath.IsEmpty() || AssetPath.Equals(TEXT("None"), ESearchCase::IgnoreCase) ||
            AssetPath.Equals(TEXT("null"), ESearchCase::IgnoreCase) ||
            AssetPath.Equals(TEXT("nullptr"), ESearchCase::IgnoreCase))
        {
            ObjectProp->SetObjectPropertyValue(PropertyAddr, nullptr);
            return true;
        }
        UObject* LoadedAsset = UEditorAssetLibrary::LoadAsset(AssetPath);
        if (!LoadedAsset && !AssetPath.Contains(TEXT(".")))
        {
            FString AssetName = FPaths::GetCleanFilename(AssetPath);
            LoadedAsset = UEditorAssetLibrary::LoadAsset(AssetPath + TEXT(".") + AssetName);
        }
        if (!LoadedAsset)
        {
            // Last resort: try StaticLoadObject with property's expected class
            LoadedAsset = StaticLoadObject(ObjectProp->PropertyClass, nullptr, *AssetPath);
        }
        if (!LoadedAsset)
        {
            OutErrorMessage = FString::Printf(TEXT("Failed to load asset for %s: %s"), *Property->GetName(), *AssetPath);
            return false;
        }
        if (!LoadedAsset->IsA(ObjectProp->PropertyClass))
        {
            OutErrorMessage = FString::Printf(TEXT("Asset %s is not a %s"),
                *LoadedAsset->GetName(), *ObjectProp->PropertyClass->GetName());
            return false;
        }
        ObjectProp->SetObjectPropertyValue(PropertyAddr, LoadedAsset);
        return true;
    }
    // ============================================
    // FStructProperty — recurse via SetStructPropertyValue
    // ============================================
    if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
    {
        // Cross-layer call: SetStructPropertyValue is a class member of
        // FSpirrowBridgeCommonUtils (not a primitive). Qualify explicitly so name
        // lookup works from namespace SpirrowBridgePrimitives.
        return FSpirrowBridgeCommonUtils::SetStructPropertyValue(PropertyAddr, StructProp, Value, OutErrorMessage);
    }
    // ============================================
    // FArrayProperty — recurse on each element
    // ============================================
    if (FArrayProperty* ArrayProp = CastField<FArrayProperty>(Property))
    {
        if (Value->Type != EJson::Array)
        {
            // Allow string fallback via ImportText_Direct (e.g. "(1,2,3)")
            if (Value->Type == EJson::String)
            {
                if (ArrayProp->ImportText_Direct(*Value->AsString(), PropertyAddr, nullptr, PPF_None))
                {
                    return true;
                }
            }
            OutErrorMessage = FString::Printf(TEXT("Array property %s requires a JSON array"), *Property->GetName());
            return false;
        }
        const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
        FScriptArrayHelper ArrayHelper(ArrayProp, PropertyAddr);
        ArrayHelper.EmptyAndAddValues(JsonArray.Num());
        for (int32 i = 0; i < JsonArray.Num(); ++i)
        {
            void* ElemAddr = ArrayHelper.GetRawPtr(i);
            FString ElemError;
            if (!SetPropertyValueAtAddress(ArrayProp->Inner, ElemAddr, JsonArray[i], ElemError))
            {
                OutErrorMessage = FString::Printf(TEXT("Array %s[%d]: %s"),
                    *Property->GetName(), i, *ElemError);
                return false;
            }
        }
        return true;
    }
    // ============================================
    // FMapProperty — recurse on each key/value
    // ============================================
    if (FMapProperty* MapProp = CastField<FMapProperty>(Property))
    {
        if (Value->Type != EJson::Object)
        {
            OutErrorMessage = FString::Printf(TEXT("Map property %s requires a JSON object"), *Property->GetName());
            return false;
        }
        const TSharedPtr<FJsonObject>& MapObj = Value->AsObject();
        FScriptMapHelper MapHelper(MapProp, PropertyAddr);
        MapHelper.EmptyValues();
        for (const auto& Pair : MapObj->Values)
        {
            int32 NewIdx = MapHelper.AddDefaultValue_Invalid_NeedsRehash();
            uint8* KeyAddr = MapHelper.GetKeyPtr(NewIdx);
            uint8* ValAddr = MapHelper.GetValuePtr(NewIdx);
            // Set key (must be a string-coercible type — wrap key as JSON string)
            TSharedPtr<FJsonValue> KeyJson = MakeShared<FJsonValueString>(FString(Pair.Key));
            FString KeyError;
            if (!SetPropertyValueAtAddress(MapProp->KeyProp, KeyAddr, KeyJson, KeyError))
            {
                OutErrorMessage = FString::Printf(TEXT("Map %s key '%s': %s"),
                    *Property->GetName(), *Pair.Key, *KeyError);
                return false;
            }
            // Set value (recursive)
            FString ValError;
            if (!SetPropertyValueAtAddress(MapProp->ValueProp, ValAddr, Pair.Value, ValError))
            {
                OutErrorMessage = FString::Printf(TEXT("Map %s['%s']: %s"),
                    *Property->GetName(), *Pair.Key, *ValError);
                return false;
            }
        }
        MapHelper.Rehash();
        return true;
    }
    // ============================================
    // FSetProperty — recurse on each element
    // ============================================
    if (FSetProperty* SetProp = CastField<FSetProperty>(Property))
    {
        if (Value->Type != EJson::Array)
        {
            OutErrorMessage = FString::Printf(TEXT("Set property %s requires a JSON array"), *Property->GetName());
            return false;
        }
        const TArray<TSharedPtr<FJsonValue>>& JsonArray = Value->AsArray();
        FScriptSetHelper SetHelper(SetProp, PropertyAddr);
        SetHelper.EmptyElements();
        for (int32 i = 0; i < JsonArray.Num(); ++i)
        {
            int32 NewIdx = SetHelper.AddDefaultValue_Invalid_NeedsRehash();
            uint8* ElemAddr = SetHelper.GetElementPtr(NewIdx);
            FString ElemError;
            if (!SetPropertyValueAtAddress(SetProp->ElementProp, ElemAddr, JsonArray[i], ElemError))
            {
                OutErrorMessage = FString::Printf(TEXT("Set %s[%d]: %s"),
                    *Property->GetName(), i, *ElemError);
                return false;
            }
        }
        SetHelper.Rehash();
        return true;
    }
    // ============================================
    // Last-resort fallback: ImportText_Direct for string input on any unhandled type
    // ============================================
    if (Value->Type == EJson::String)
    {
        if (Property->ImportText_Direct(*Value->AsString(), PropertyAddr, nullptr, PPF_None))
        {
            return true;
        }
    }

    OutErrorMessage = FString::Printf(TEXT("Unsupported property type '%s' for %s"),
        *Property->GetClass()->GetName(), *Property->GetName());
    return false;
}