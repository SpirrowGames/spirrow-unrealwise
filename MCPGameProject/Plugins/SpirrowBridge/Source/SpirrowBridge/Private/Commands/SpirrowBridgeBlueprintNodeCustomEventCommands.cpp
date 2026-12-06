// add_custom_event: a UK2Node_CustomEvent in an event graph, optionally created
// from a delegate input pin the way the editor's "Add Custom Event" on a
// dragged delegate pin does (the event takes the delegate's signature and its
// delegate output is wired to that pin). Member of
// FSpirrowBridgeBlueprintNodeCoreCommands; lives in its own file only to keep
// SpirrowBridgeBlueprintNodeCoreCommands.cpp from growing further.

#include "Commands/SpirrowBridgeBlueprintNodeCoreCommands.h"
#include "Commands/SpirrowBridgeCommonUtils.h"
#include "Engine/Blueprint.h"
#include "Engine/MemberReference.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_BaseMCDelegate.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_Event.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/Kismet2NameValidators.h"

namespace
{
    /**
     * Why Name cannot be the name of a new custom event in Blueprint: an event
     * (custom or override) already uses it, a graph has it, the parent classes
     * or this Blueprint's class already have a function with it, or the
     * Blueprint's name validator (variables, components, reserved names,
     * invalid characters) refuses it. Empty when the name is free.
     * OutReason is a code that does not depend on the editor's language.
     */
    FString WhyEventNameIsTaken(UBlueprint* Blueprint, const FName Name, FString& OutReason)
    {
        TArray<UK2Node_Event*> EventNodes;
        FBlueprintEditorUtils::GetAllNodesOfClass(Blueprint, EventNodes);
        for (const UK2Node_Event* EventNode : EventNodes)
        {
            if (EventNode && EventNode->GetFunctionName() == Name)
            {
                OutReason = EventNode->IsA<UK2Node_CustomEvent>() ? TEXT("custom_event_exists") : TEXT("event_exists");
                return FString::Printf(TEXT("the Blueprint already has an event named '%s' (node %s)"),
                    *EventNode->GetFunctionName().ToString(), *EventNode->NodeGuid.ToString());
            }
        }

        if (FSpirrowBridgeCommonUtils::FindGraphByName(Blueprint, Name.ToString()))
        {
            OutReason = TEXT("graph_exists");
            return FString::Printf(TEXT("the Blueprint already has a graph named '%s'"), *Name.ToString());
        }

        if (Blueprint->ParentClass && Blueprint->ParentClass->FindFunctionByName(Name))
        {
            OutReason = TEXT("parent_function_exists");
            return FString::Printf(TEXT("'%s' is already a function of the parent class %s"),
                *Name.ToString(), *Blueprint->ParentClass->GetName());
        }

        if (Blueprint->SkeletonGeneratedClass && Blueprint->SkeletonGeneratedClass->FindFunctionByName(Name))
        {
            OutReason = TEXT("function_exists");
            return FString::Printf(TEXT("'%s' is already a function of this Blueprint"), *Name.ToString());
        }

        FKismetNameValidator Validator(Blueprint);
        const EValidatorResult Result = Validator.IsValid(Name);
        if (Result != EValidatorResult::Ok)
        {
            switch (Result)
            {
            case EValidatorResult::EmptyName:                 OutReason = TEXT("empty_name"); break;
            case EValidatorResult::TooLong:                   OutReason = TEXT("name_too_long"); break;
            case EValidatorResult::ContainsInvalidCharacters: OutReason = TEXT("invalid_characters"); break;
            default:                                          OutReason = TEXT("name_in_use"); break;
            }
            return INameValidatorInterface::GetErrorString(Name.ToString(), Result);
        }
        return FString();
    }

    /** Signature function of a delegate pin, or null when it cannot be resolved. */
    const UFunction* GetDelegatePinSignature(const UEdGraphPin* Pin)
    {
        if (!Pin)
        {
            return nullptr;
        }
        if (const UFunction* Signature = FMemberReference::ResolveSimpleMemberReference<UFunction>(Pin->PinType.PinSubCategoryMemberReference))
        {
            return Signature;
        }
        // Bind / Unbind Event to a dispatcher: the node knows the dispatcher's signature.
        if (const UK2Node_BaseMCDelegate* DelegateNode = Cast<UK2Node_BaseMCDelegate>(Pin->GetOwningNode()))
        {
            if (DelegateNode->GetDelegatePin() == Pin)
            {
                return DelegateNode->GetDelegateSignature();
            }
        }
        return nullptr;
    }

    TArray<TSharedPtr<FJsonValue>> DescribeAllPins(const UEdGraphNode* Node)
    {
        TArray<TSharedPtr<FJsonValue>> Out;
        for (const UEdGraphPin* Pin : Node->Pins)
        {
            if (!Pin)
            {
                continue;
            }
            TSharedPtr<FJsonObject> PinObj = MakeShared<FJsonObject>();
            PinObj->SetStringField(TEXT("name"), Pin->PinName.ToString());
            PinObj->SetStringField(TEXT("direction"), Pin->Direction == EGPD_Input ? TEXT("Input") : TEXT("Output"));
            PinObj->SetStringField(TEXT("type"), Pin->PinType.PinCategory.ToString());
            PinObj->SetStringField(TEXT("full_type"), FSpirrowBridgeCommonUtils::DescribePinType(Pin->PinType));
            PinObj->SetBoolField(TEXT("connected"), Pin->LinkedTo.Num() > 0);
            Out.Add(MakeShared<FJsonValueObject>(PinObj));
        }
        return Out;
    }
}

TSharedPtr<FJsonObject> FSpirrowBridgeBlueprintNodeCoreCommands::HandleAddCustomEvent(const TSharedPtr<FJsonObject>& Params)
{
    FString EventName;
    if (auto Error = FSpirrowBridgeCommonUtils::ValidateRequiredString(Params, TEXT("event_name"), EventName))
    {
        return Error;
    }
    EventName.TrimStartAndEndInline();

    FVector2D NodePosition(0.0f, 0.0f);
    if (Params->HasField(TEXT("node_position")))
    {
        NodePosition = FSpirrowBridgeCommonUtils::GetVector2DFromJson(Params, TEXT("node_position"));
    }

    FString DelegateNodeId, DelegatePinName;
    Params->TryGetStringField(TEXT("delegate_node_id"), DelegateNodeId);
    Params->TryGetStringField(TEXT("delegate_pin"), DelegatePinName);
    const bool bBindToDelegate = !DelegateNodeId.IsEmpty() || !DelegatePinName.IsEmpty();
    if (bBindToDelegate && (DelegateNodeId.IsEmpty() || DelegatePinName.IsEmpty()))
    {
        return FSpirrowBridgeCommonUtils::CreateErrorResponse(
            ESpirrowErrorCode::InvalidParams,
            TEXT("delegate_node_id and delegate_pin must be given together (or both omitted for an unbound custom event)"));
    }

    UBlueprint* Blueprint = nullptr;
    if (auto Error = FSpirrowBridgeCommonUtils::ResolveTargetBlueprint(Params, Blueprint))
    {
        return Error;
    }

    UEdGraph* Graph = nullptr;
    if (auto Error = FSpirrowBridgeCommonUtils::ResolveTargetGraph(Params, Blueprint, Graph))
    {
        return Error;
    }
    if (!Blueprint->UbergraphPages.Contains(Graph))
    {
        // The editor does not offer custom events in function or macro graphs either.
        TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
        Details->SetStringField(TEXT("reason"), TEXT("not_an_event_graph"));
        Details->SetStringField(TEXT("graph_name"), Graph->GetName());
        return FSpirrowBridgeCommonUtils::CreateErrorResponse(
            ESpirrowErrorCode::InvalidOperation,
            FString::Printf(TEXT("Graph '%s' is not an event graph; a custom event can only be placed in an event graph. No node was added."),
                *Graph->GetName()),
            Details);
    }

    // Validate everything before creating anything, so a refusal leaves no node behind.
    const FName EventFName(*EventName);
    {
        FString Reason;
        const FString Why = WhyEventNameIsTaken(Blueprint, EventFName, Reason);
        if (!Why.IsEmpty())
        {
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), Reason);
            Details->SetStringField(TEXT("event_name"), EventName);
            const bool bInUse = Reason != TEXT("empty_name") && Reason != TEXT("name_too_long") && Reason != TEXT("invalid_characters");
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                bInUse ? ESpirrowErrorCode::NodeAlreadyExists : ESpirrowErrorCode::InvalidParamValue,
                FString::Printf(TEXT("Cannot add custom event '%s': %s. No node was added."), *EventName, *Why),
                Details);
        }
    }

    UEdGraphNode* DelegateNode = nullptr;
    UEdGraphPin* DelegatePin = nullptr;
    const UFunction* Signature = nullptr;
    if (bBindToDelegate)
    {
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            if (Node && Node->NodeGuid.ToString() == DelegateNodeId)
            {
                DelegateNode = Node;
                break;
            }
        }
        if (!DelegateNode)
        {
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), TEXT("delegate_node_not_found"));
            Details->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
            Details->SetStringField(TEXT("graph_name"), Graph->GetName());
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::NodeNotFound,
                FString::Printf(TEXT("Node %s not found in graph '%s'. No node was added."), *DelegateNodeId, *Graph->GetName()),
                Details);
        }

        // Exact name first, then case-insensitive; any direction, so that an
        // existing pin of the wrong kind is reported as such, not as missing.
        for (UEdGraphPin* Pin : DelegateNode->Pins)
        {
            if (Pin && Pin->PinName.ToString() == DelegatePinName)
            {
                DelegatePin = Pin;
                break;
            }
        }
        if (!DelegatePin)
        {
            for (UEdGraphPin* Pin : DelegateNode->Pins)
            {
                if (Pin && Pin->PinName.ToString().Equals(DelegatePinName, ESearchCase::IgnoreCase))
                {
                    DelegatePin = Pin;
                    break;
                }
            }
        }

        TArray<TSharedPtr<FJsonValue>> DelegateInputs;
        for (const UEdGraphPin* Pin : DelegateNode->Pins)
        {
            if (Pin && Pin->Direction == EGPD_Input && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Delegate)
            {
                DelegateInputs.Add(MakeShared<FJsonValueString>(Pin->PinName.ToString()));
            }
        }

        if (!DelegatePin)
        {
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), TEXT("pin_not_found"));
            Details->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
            Details->SetStringField(TEXT("delegate_pin"), DelegatePinName);
            Details->SetArrayField(TEXT("delegate_input_pins"), DelegateInputs);
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::PinNotFound,
                FString::Printf(TEXT("Node %s has no pin named '%s'. No node was added."), *DelegateNodeId, *DelegatePinName),
                Details);
        }
        if (DelegatePin->Direction != EGPD_Input || DelegatePin->PinType.PinCategory != UEdGraphSchema_K2::PC_Delegate)
        {
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), TEXT("not_a_delegate_input_pin"));
            Details->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
            Details->SetStringField(TEXT("delegate_pin"), DelegatePin->PinName.ToString());
            Details->SetStringField(TEXT("pin_direction"), DelegatePin->Direction == EGPD_Input ? TEXT("Input") : TEXT("Output"));
            Details->SetStringField(TEXT("pin_type"), FSpirrowBridgeCommonUtils::DescribePinType(DelegatePin->PinType));
            Details->SetArrayField(TEXT("delegate_input_pins"), DelegateInputs);
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::InvalidOperation,
                FString::Printf(TEXT("Pin '%s' of node %s is not a delegate input pin (it is an %s pin of type %s). No node was added."),
                    *DelegatePin->PinName.ToString(), *DelegateNodeId,
                    DelegatePin->Direction == EGPD_Input ? TEXT("input") : TEXT("output"),
                    *FSpirrowBridgeCommonUtils::DescribePinType(DelegatePin->PinType)),
                Details);
        }
        if (DelegatePin->LinkedTo.Num() > 0)
        {
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), TEXT("pin_already_connected"));
            Details->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
            Details->SetStringField(TEXT("delegate_pin"), DelegatePin->PinName.ToString());
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::InvalidOperation,
                FString::Printf(TEXT("Delegate pin '%s' of node %s is already connected. Disconnect it first (disconnect_blueprint_nodes). No node was added."),
                    *DelegatePin->PinName.ToString(), *DelegateNodeId),
                Details);
        }

        Signature = GetDelegatePinSignature(DelegatePin);
        if (!Signature)
        {
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), TEXT("signature_not_resolved"));
            Details->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
            Details->SetStringField(TEXT("delegate_pin"), DelegatePin->PinName.ToString());
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::OperationFailed,
                FString::Printf(TEXT("Could not resolve the delegate signature of pin '%s'. No node was added."),
                    *DelegatePin->PinName.ToString()),
                Details);
        }
    }

    // Same construction as a node placed from the palette: new GUID, placed,
    // default pins; then the signature's parameters as the event's output pins.
    UK2Node_CustomEvent* EventNode = NewObject<UK2Node_CustomEvent>(Graph);
    EventNode->CustomFunctionName = EventFName;
    EventNode->SetFlags(RF_Transactional);
    EventNode->NodePosX = FMath::RoundToInt(NodePosition.X);
    EventNode->NodePosY = FMath::RoundToInt(NodePosition.Y);
    Graph->Modify();
    Graph->AddNode(EventNode, /*bFromUI=*/ false, /*bSelectNewNode=*/ false);
    EventNode->CreateNewGuid();
    EventNode->PostPlacedNewNode();
    EventNode->AllocateDefaultPins();

    if (Signature)
    {
        // SetDelegateSignature only rewrites the user-defined pin list; the
        // pins themselves are made when the node is reconstructed.
        EventNode->SetDelegateSignature(Signature);
        EventNode->ReconstructNode();

        // Every parameter of the signature must now be an output pin of the event.
        TArray<FString> MissingParams;
        for (TFieldIterator<FProperty> It(Signature); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
        {
            if (!It->HasAnyPropertyFlags(CPF_ReturnParm) && !EventNode->FindPin(It->GetFName(), EGPD_Output))
            {
                MissingParams.Add(It->GetName());
            }
        }
        if (MissingParams.Num() > 0)
        {
            FBlueprintEditorUtils::RemoveNode(Blueprint, EventNode, /*bDontRecompile=*/ true);
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), TEXT("signature_not_applied"));
            Details->SetStringField(TEXT("signature"), Signature->GetPathName());
            TArray<TSharedPtr<FJsonValue>> Missing;
            for (const FString& Param : MissingParams)
            {
                Missing.Add(MakeShared<FJsonValueString>(Param));
            }
            Details->SetArrayField(TEXT("missing_params"), Missing);
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::NodeCreationFailed,
                FString::Printf(TEXT("The custom event did not take the signature %s (no pin for: %s). The node was removed."),
                    *Signature->GetName(), *FString::Join(MissingParams, TEXT(", "))),
                Details);
        }

        FString ConnectError, ConnectReason;
        const bool bConnected = FSpirrowBridgeCommonUtils::ConnectGraphNodes(
            Graph, EventNode, UK2Node_Event::DelegateOutputName.ToString(),
            DelegateNode, DelegatePin->PinName.ToString(), ConnectError, &ConnectReason);
        if (!bConnected || !DelegatePin->LinkedTo.Num())
        {
            FBlueprintEditorUtils::RemoveNode(Blueprint, EventNode, /*bDontRecompile=*/ true);
            TSharedPtr<FJsonObject> Details = MakeShared<FJsonObject>();
            Details->SetStringField(TEXT("reason"), ConnectReason.IsEmpty() ? FString(TEXT("not_connected")) : ConnectReason);
            Details->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
            Details->SetStringField(TEXT("delegate_pin"), DelegatePin->PinName.ToString());
            Details->SetStringField(TEXT("signature"), Signature->GetPathName());
            return FSpirrowBridgeCommonUtils::CreateErrorResponse(
                ESpirrowErrorCode::ConnectionFailed,
                FString::Printf(TEXT("Created the custom event but could not connect it to '%s': %s. The node was removed."),
                    *DelegatePin->PinName.ToString(), *ConnectError),
                Details);
        }
    }

    // A custom event adds a function to the generated class.
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);

    TSharedPtr<FJsonObject> ResultObj = MakeShared<FJsonObject>();
    ResultObj->SetBoolField(TEXT("success"), true);
    ResultObj->SetStringField(TEXT("node_id"), EventNode->NodeGuid.ToString());
    ResultObj->SetStringField(TEXT("node_class"), EventNode->GetClass()->GetName());
    ResultObj->SetStringField(TEXT("event_name"), EventNode->CustomFunctionName.ToString());
    ResultObj->SetStringField(TEXT("graph_name"), Graph->GetName());
    ResultObj->SetBoolField(TEXT("bound_to_delegate"), Signature != nullptr);
    if (Signature)
    {
        ResultObj->SetStringField(TEXT("delegate_node_id"), DelegateNodeId);
        ResultObj->SetStringField(TEXT("delegate_pin"), DelegatePin->PinName.ToString());
        ResultObj->SetStringField(TEXT("signature"), Signature->GetPathName());
    }
    ResultObj->SetArrayField(TEXT("pins"), DescribeAllPins(EventNode));
    return ResultObj;
}
