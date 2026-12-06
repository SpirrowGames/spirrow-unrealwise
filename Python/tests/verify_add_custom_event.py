"""Verification for add_custom_event (Custom Event node, optionally bound to a delegate pin).

- A) a custom event alone: node_id, event_name, pins (OutputDelegate + then,
     no parameters); find_blueprint_nodes sees it.
- B) bound to the 'Delegate' pin of KismetSystemLibrary.K2_SetTimerDelegate
     (FTimerDynamicDelegate, no parameters): the event's OutputDelegate and the
     call's Delegate pin are connected.
- C) bound to the 'OnLoaded' pin of KismetSystemLibrary.LoadAsset
     (FOnAssetLoaded, one parameter 'Loaded'): the event has a 'Loaded' output
     pin of an object type, i.e. the signature was taken from the pin.
- D) BeginPlay -> Set Timer by Event wired, compile_blueprint reports no errors.
- E) refusals, each leaving the node count unchanged: unknown pin, a pin that
     is not a delegate input, a delegate pin that is already connected,
     duplicate event name, a parent-class function name, unknown node id,
     only one of delegate_node_id / delegate_pin.
- F) the temp Blueprint is deleted.

Everything uses engine classes only.
Prereq: an editor running with the rebuilt SpirrowBridge plugin
(UNREAL_PORT selects the bridge port, default 55557).
"""
import sys, os, re, time
try:
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
except Exception:
    pass
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from unreal_mcp_server import get_unreal_connection


BP_PATH = "/Game/SpirrowVerifyTmp"
BP_NAME = f"BP_VerifyCustomEvent_{int(time.time())}"
RESULTS = []
SKIPPED = []
GUID_RE = re.compile(r"^[0-9A-F]{32}$")


def data(r):
    if not isinstance(r, dict):
        return {}
    inner = r.get("result", r)
    return inner.get("data", inner) if isinstance(inner, dict) else {}


def is_error(r):
    return not isinstance(r, dict) or r.get("status") == "error" or data(r).get("success") is False


def err(r):
    return str(r.get("error", "")) if isinstance(r, dict) else ""


def code(r):
    return r.get("error_code") if isinstance(r, dict) else None


def reason(r):
    return ((r.get("details") or {}) if isinstance(r, dict) else {}).get("reason")


def send(command, params):
    unreal = get_unreal_connection()
    if not unreal:
        raise RuntimeError("no connection to the editor")
    r = unreal.send_command(command, params)
    if r is None:
        raise RuntimeError(f"{command}: no response (editor crashed or timed out)")
    return r


def bp(command, **params):
    params.update({"blueprint_name": BP_NAME, "path": BP_PATH})
    return send(command, params)


def check(name, cond, detail=""):
    RESULTS.append((name, bool(cond)))
    print(f"  [{'PASS' if cond else 'FAIL'}] {name}" + (f"  ({detail})" if detail and not cond else ""))


def skip(name, why):
    SKIPPED.append(name)
    print(f"  [SKIP] {name}  ({why})")


def nodes():
    return data(bp("find_blueprint_nodes")).get("nodes", [])


def node(node_id):
    for n in nodes():
        if n.get("node_id") == node_id:
            return n
    return {}


def pin(node_id, pin_name):
    for p in node(node_id).get("pins", []):
        if p["name"] == pin_name:
            return p
    return {}


def pins_by_name(resp):
    return {p["name"]: p for p in data(resp).get("pins", [])}


def add_call(function_name, pos):
    r = bp("add_blueprint_function_node", target="KismetSystemLibrary", function_name=function_name, node_position=pos)
    return r, data(r).get("node_id")


def test_custom_events():
    r = send("create_blueprint", {"name": BP_NAME, "parent_class": "Actor", "path": BP_PATH})
    if is_error(r):
        raise RuntimeError(f"create_blueprint failed: {r}")

    # A) alone
    r = bp("add_custom_event", event_name="CE_Alone", node_position=[0, 600])
    d = data(r)
    check("A) add_custom_event succeeds", not is_error(r), str(r)[:300])
    alone = d.get("node_id", "")
    check("A) node_id is a GUID", bool(GUID_RE.match(alone)), alone)
    check("A) event_name echoed", d.get("event_name") == "CE_Alone", str(d.get("event_name")))
    check("A) node_class is K2Node_CustomEvent", d.get("node_class") == "K2Node_CustomEvent", str(d.get("node_class")))
    check("A) not bound", d.get("bound_to_delegate") is False, str(d.get("bound_to_delegate")))
    pins = pins_by_name(r)
    check("A) pins: OutputDelegate (Output, delegate) and then (Output, exec)",
          pins.get("OutputDelegate", {}).get("direction") == "Output" and pins.get("OutputDelegate", {}).get("type") == "delegate"
          and pins.get("then", {}).get("type") == "exec", str(pins))
    check("A) no parameter pins", set(pins) == {"OutputDelegate", "then"}, str(sorted(pins)))
    check("A) find_blueprint_nodes sees the node", bool(node(alone)), alone)

    # B) bound to K2_SetTimerDelegate.Delegate
    r, timer = add_call("K2_SetTimerDelegate", [300, 0])
    check("B) Set Timer by Event node placed", not is_error(r) and bool(timer), str(r)[:300])
    check("B) its Delegate pin is a delegate input", pin(timer, "Delegate").get("type") == "delegate"
          and pin(timer, "Delegate").get("direction") == "Input", str(pin(timer, "Delegate")))
    r = bp("add_custom_event", event_name="CE_OnTimer", delegate_node_id=timer, delegate_pin="Delegate", node_position=[0, 300])
    d = data(r)
    check("B) bound add_custom_event succeeds", not is_error(r), str(r)[:400])
    bound = d.get("node_id", "")
    check("B) bound_to_delegate + signature", d.get("bound_to_delegate") is True and "TimerDynamicDelegate" in str(d.get("signature")),
          str(d.get("signature")))
    check("B) response says OutputDelegate is connected", pins_by_name(r).get("OutputDelegate", {}).get("connected") is True,
          str(pins_by_name(r).get("OutputDelegate")))
    check("B) the call's Delegate pin is connected", pin(timer, "Delegate").get("connected") is True, str(pin(timer, "Delegate")))
    check("B) the event has no parameter pins (signature has none)", set(pins_by_name(r)) == {"OutputDelegate", "then"},
          str(sorted(pins_by_name(r))))

    # C) bound to a delegate with a parameter
    r, loader = add_call("LoadAsset", [300, 900])
    if is_error(r) or not loader:
        skip("C) LoadAsset bound event has a 'Loaded' object pin", f"LoadAsset node not placed: {err(r)[:150]}")
    else:
        r = bp("add_custom_event", event_name="CE_OnLoaded", delegate_node_id=loader, delegate_pin="OnLoaded", node_position=[0, 900])
        lp = pins_by_name(r).get("Loaded", {})
        check("C) bound to LoadAsset.OnLoaded", not is_error(r) and pin(loader, "OnLoaded").get("connected") is True, str(r)[:400])
        check("C) the event has an output pin 'Loaded' of an object type",
              lp.get("direction") == "Output" and lp.get("type") == "object", str(lp))
        # The latent node needs an exec input to compile cleanly.
        r = bp("connect_blueprint_nodes", source_node_id=data(r).get("node_id", ""), source_pin="then",
               target_node_id=loader, target_pin="execute")
        check("C) the event's exec can drive the LoadAsset node", not is_error(r), str(r)[:300])

    # D) BeginPlay -> timer, compile
    # A new Actor Blueprint already has a (ghost) BeginPlay node; add one only if it does not.
    begin = next((n["node_id"] for n in nodes() if n.get("name") == "ReceiveBeginPlay"), None)
    if not begin:
        begin = data(bp("add_blueprint_event_node", event_name="ReceiveBeginPlay", node_position=[0, 0])).get("node_id")
    check("D) BeginPlay node available", bool(begin), str(begin))
    r = bp("connect_blueprint_nodes", source_node_id=begin, source_pin="then", target_node_id=timer, target_pin="execute")
    check("D) BeginPlay -> Set Timer by Event", not is_error(r), str(r)[:300])
    r = bp("set_node_pin_value", node_id=timer, pin_name="Time", pin_value="1.0")
    check("D) Time literal set", not is_error(r), str(r)[:300])
    r = bp("compile_blueprint")
    d = data(r)
    check("D) compile_blueprint succeeds with no errors",
          not is_error(r) and d.get("status") in ("UpToDate", "UpToDateWithWarnings") and not d.get("errors"),
          str(r)[:600])

    # E) refusals - none may add a node
    def refused(label, expect_code, expect_reason, **params):
        before = len(nodes())
        r = bp("add_custom_event", **params)
        after = len(nodes())
        ok = is_error(r) and (expect_code is None or code(r) == expect_code) and (expect_reason is None or reason(r) == expect_reason)
        check(f"E) {label}", ok, f"code={code(r)} reason={reason(r)} err={err(r)[:200]}")
        check(f"E) {label}: no node added", after == before, f"{before} -> {after}")
        print(f"      -> {err(r)[:160]}")

    r, timer2 = add_call("K2_SetTimerDelegate", [300, 1200])
    refused("unknown pin is refused (PinNotFound)", 1206, "pin_not_found",
            event_name="CE_BadPin", delegate_node_id=timer2, delegate_pin="NoSuchPin")
    refused("non-delegate pin is refused", 1212, "not_a_delegate_input_pin",
            event_name="CE_NotDelegate", delegate_node_id=timer2, delegate_pin="Time")
    refused("output pin is refused", 1212, "not_a_delegate_input_pin",
            event_name="CE_OutputPin", delegate_node_id=timer2, delegate_pin="ReturnValue")
    refused("already-connected delegate pin is refused", 1212, "pin_already_connected",
            event_name="CE_Twice", delegate_node_id=timer, delegate_pin="Delegate")
    refused("duplicate custom event name is refused", 1217, "custom_event_exists", event_name="CE_Alone")
    refused("duplicate name, case-insensitive", 1217, "custom_event_exists", event_name="ce_alone")
    refused("event name already used by an event node is refused", 1217, "event_exists", event_name="ReceiveBeginPlay")
    refused("parent-class function name is refused", 1217, "parent_function_exists", event_name="K2_DestroyActor")
    refused("unknown delegate node is refused", 1210, "delegate_node_not_found",
            event_name="CE_NoNode", delegate_node_id="0" * 32, delegate_pin="Delegate")
    refused("delegate_pin without delegate_node_id is refused", 1002, None, event_name="CE_Half", delegate_pin="Delegate")

    r = bp("compile_blueprint")
    check("E) still compiles after the refusals", not is_error(r) and not data(r).get("errors"), str(r)[:400])


def cleanup():
    r = send("delete_asset", {"asset_path": f"{BP_PATH}/{BP_NAME}"})
    check("F) temp Blueprint deleted", not is_error(r), str(r)[:300])
    r = send("create_blueprint", {"name": BP_NAME, "parent_class": "Actor", "path": BP_PATH})
    # If the name is free again the asset is gone; delete the probe right away.
    gone = not is_error(r)
    send("delete_asset", {"asset_path": f"{BP_PATH}/{BP_NAME}"})
    check("F) the asset no longer exists", gone, str(r)[:300])


def main():
    print("=" * 60)
    print(f"add_custom_event verification ({BP_PATH}/{BP_NAME})")
    print("=" * 60)
    try:
        test_custom_events()
    except Exception as e:
        print(f"  EXCEPTION: {e!r}")
        RESULTS.append(("test_custom_events ran to completion", False))
    finally:
        try:
            cleanup()
        except Exception as e:
            print(f"  EXCEPTION in cleanup: {e!r}")
            RESULTS.append(("cleanup ran to completion", False))
    passed = sum(1 for _, c in RESULTS if c)
    print(f"\n{passed}/{len(RESULTS)} passed, {len(SKIPPED)} skipped")
    return 0 if RESULTS and passed == len(RESULTS) else 1


if __name__ == "__main__":
    sys.exit(main())
