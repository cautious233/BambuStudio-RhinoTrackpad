#!/usr/bin/env python3
"""MCP stdio adapter for the running macOS community build of Bambu Studio."""
import argparse
import json
import os
from pathlib import Path
import socket
import sys

DEFAULT_PROFILE = Path.home() / "Library/Application Support/BambuStudio"
TEXT = {"type": "string", "minLength": 1, "maxLength": 128}
DEVICE = {"device_id": dict(TEXT, description="Exact dev_id from list_printers")}
COLOR = {"type": "string", "pattern": "^#[0-9A-Fa-f]{6}$"}

def integer(low, high):
    return {"type": "integer", "minimum": low, "maximum": high}

def obj(fields, required=None):
    return {"type": "object", "properties": fields, "additionalProperties": False,
            "required": list(fields) if required is None else required}

def tool(name, description, schema, write=False, destructive=False):
    return {"name": name, "description": description, "inputSchema": schema,
            "annotations": {"readOnlyHint": not write, "destructiveHint": destructive}}

PATCH = obj({"note": {"type": "string", "maxLength": 1024}, "color_code": COLOR,
             "net_weight": integer(0, 100000), "total_net_weight": integer(0, 100000)}, [])
PATCH["minProperties"] = 1
TOOLS = [
    tool("list_printers", "List printers available to Studio and the selected device ID.", obj({})),
    tool("select_printer", "Select the printer in Studio. Connection and first telemetry may take a moment.", obj(DEVICE), True),
    tool("rename_printer", "Rename the bound printer through Studio's network plugin.", obj(dict(DEVICE, name=dict(TEXT, maxLength=31))), True),
    tool("device_status", "Get connection state and available live temperatures, last report time and job progress.", obj(DEVICE)),
    tool("list_filament_presets", "List installed filament types, vendors and IDs accepted by the slot editor.", obj({})),
    tool("list_spools", "Read the filament inventory cache, spool IDs, weights in grams and cloud synchronization state.", obj({})),
    tool("refresh_spools", "Request an inventory pull from the signed-in Studio account. Poll list_spools.", obj({}), True),
    tool("update_spool", "Edit cloud inventory note, single color or weight in grams. Read back after cloud synchronization.", obj({"spool_id": TEXT, "patch": PATCH}), True),
    tool("list_ams", "Read AMS units, slots, external spools and reported remaining material on the selected printer.", obj(DEVICE)),
    tool("update_ams_slot", "Set the material preset and single color of an editable, occupied third-party slot on the selected printer. Read back with list_ams.", obj(dict(DEVICE, ams_id=integer(0,255), slot_id=integer(0,255), filament_id=TEXT, color=COLOR)), True),
    tool("print_job", "Read the selected printer's current job ID, state, layer, remaining seconds and progress.", obj(DEVICE)),
    tool("print_history", "Read a page of print jobs in the signed-in Studio cloud account.", obj({"offset":integer(0,1000000), "limit":integer(1,50)})),
    tool("control_print_job", "Request pause, resume, or cancellation of the identified live job. Re-read print_job to confirm.", obj(dict(DEVICE, job_id=TEXT, action={"type":"string","enum":["pause","resume","cancel"]})), True, True),
    tool("open_print_dialog", "Open Studio's native print flow for the current sliced plate. Inspect the target and mapping with print_dialog_status.", obj({}), True),
    tool("print_dialog_status", "Read the visible print dialog's target, project, plate, AMS mapping and readiness.", obj({})),
    tool("submit_print_job", "Invoke Send for the exact plan returned by print_dialog_status, using Studio's normal preflight and prompts. Check print_job for acceptance.", obj({"plan":{"type":"object","description":"Unmodified ready plan returned by print_dialog_status"}}), True, True),
]
BY_NAME = {t["name"]: t for t in TOOLS}

def validate(v, s):
    t = s["type"]
    expected = {"object":dict, "integer":int, "string":str}[t]
    if type(v) is not expected:
        raise ValueError("Expected " + t)
    if t == "object" and "properties" in s:
        props = s["properties"]
        if set(v) - set(props) or set(s["required"]) - set(v) or len(v) < s.get("minProperties",0):
            raise ValueError("Unexpected or missing argument")
        for k, value in v.items():
            validate(value, props[k])
    elif t == "integer" and not s["minimum"] <= v <= s["maximum"]:
        raise ValueError("Number out of range")
    elif t == "string":
        if not s.get("minLength",0) <= len(v) <= s.get("maxLength",128):
            raise ValueError("Invalid string length")
        if "enum" in s and v not in s["enum"]:
            raise ValueError("Invalid option")
        if s == COLOR and (len(v)!=7 or v[0]!="#" or any(c not in "0123456789abcdefABCDEF" for c in v[1:])):
            raise ValueError("Color must be #RRGGBB")

def studio(profile, name, arguments):
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
        sock.settimeout(30)
        try:
            sock.connect(os.fspath(profile / "mcp/studio.sock"))
        except OSError as err:
            raise ValueError("Open the MCP-enabled Studio with this data profile: " + str(profile)) from err
        sock.sendall((json.dumps({"name":name,"arguments":arguments})+"\n").encode())
        with sock.makefile("rb") as stream:
            data = stream.readline(16*1024*1024)
        if not data.endswith(b"\n"):
            raise ValueError("Incomplete Studio response. Check the current state before repeating a write.")
        response = json.loads(data)
        if "error" in response:
            raise ValueError(response["error"])
        return response["result"]

def answer(msg, profile):
    if not isinstance(msg,dict) or msg.get("jsonrpc")!="2.0" or not isinstance(msg.get("method"),str):
        return {"jsonrpc":"2.0","id":None,"error":{"code":-32600,"message":"Invalid request"}}
    if "id" not in msg:
        return None
    out={"jsonrpc":"2.0","id":msg["id"]}
    method=msg["method"]
    params=msg.get("params",{})
    if not isinstance(params,dict):
        out["error"]={"code":-32602,"message":"Expected params object"}
    elif method=="initialize":
        versions=("2025-11-25","2025-06-18","2025-03-26","2024-11-05")
        v=params.get("protocolVersion")
        out["result"]={"protocolVersion":v if v in versions else versions[0],
                       "capabilities":{"tools":{}}, "serverInfo":{"name":"bambu-studio","version":"1.0.0"}}
    elif method=="ping":
        out["result"]={}
    elif method=="tools/list":
        out["result"]={"tools":TOOLS}
    elif method=="tools/call":
        try:
            name=params.get("name")
            if not isinstance(name,str) or name not in BY_NAME:
                raise ValueError("Unknown Studio tool")
            args=params.get("arguments",{})
            validate(args,BY_NAME[name]["inputSchema"])
            result=studio(profile,name,args)
            out["result"]={"content":[{"type":"text","text":json.dumps(result,ensure_ascii=False)}]}
        except (ValueError,OSError) as err:
            out["result"]={"isError":True,"content":[{"type":"text","text":str(err)}]}
    else:
        out["error"]={"code":-32601,"message":"Unknown method"}
    return out

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--datadir",type=Path,default=DEFAULT_PROFILE)
    profile=parser.parse_args().datadir
    for line in sys.stdin.buffer:
        try:
            reply=answer(json.loads(line),profile)
        except (ValueError,RecursionError):
            reply={"jsonrpc":"2.0","id":None,"error":{"code":-32700,"message":"Invalid JSON"}}
        if reply is not None:
            print(json.dumps(reply,ensure_ascii=False),flush=True)
