#!/usr/bin/env python3
"""Convert SPT / Tarkov rig grid data into tetris_pockets strings.

The live Lua parser accepts only `id:COLUMNSxROWS` entries. This tool writes
that string and keeps the extra Tarkov layout facts in a sidecar JSON file:
pocket arrangement, filters, armor slots, and item size.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
import urllib.request
from pathlib import Path
from typing import Any

VEST_PARENT = "5448e5284bdc2dcb718b4567"
ITEMS_URL = "https://json.tarkov.dev/regular/items"
ITEMS_EN_URL = "https://json.tarkov.dev/regular/items_en"
GRIDS_URL = "https://raw.githubusercontent.com/the-hideout/tarkov-dev/main/src/data/item-grids.json"
ID_SAFE = re.compile(r"[^A-Za-z0-9_]+")


def load_json(path: Path) -> Any:
    with path.open(encoding="utf-8") as handle:
        return json.load(handle)


def download(url: str, dest: Path) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    request = urllib.request.Request(url, headers={"User-Agent": "tetris-inventory-spt-rig-convert"})
    with urllib.request.urlopen(request, timeout=120) as response, dest.open("wb") as handle:
        handle.write(response.read())


def pocket_id(index: int, raw_name: str | None) -> str:
    if raw_name:
        cleaned = ID_SAFE.sub("_", raw_name).strip("_").lower()
        if cleaned and cleaned[0].isdigit():
            cleaned = "pocket_" + cleaned
        if cleaned:
            return cleaned
    return f"pocket_{index}"


def unique_ids(ids: list[str]) -> list[str]:
    seen: dict[str, int] = {}
    result = []
    for value in ids:
        count = seen.get(value, 0) + 1
        seen[value] = count
        result.append(value if count == 1 else f"{value}_{count}")
    return result


def tetris_pockets(pockets: list[dict[str, Any]]) -> str:
    return ",".join(f"{pocket['id']}:{pocket['columns']}x{pocket['rows']}" for pocket in pockets)


def category_name(categories: dict[str, Any], category_id: str) -> str:
    entry = categories.get(category_id) or {}
    return entry.get("normalizedName") or entry.get("name") or category_id


def resolve_ids(values: list[Any], categories: dict[str, Any], names: dict[str, str]) -> list[dict[str, str]]:
    resolved = []
    for value in values or []:
        item_id = value.get("id") if isinstance(value, dict) else str(value)
        label = None
        if item_id in categories:
            label = category_name(categories, item_id)
        elif item_id in names:
            label = names[item_id]
        resolved.append({"id": item_id, "name": label or item_id})
    return resolved


def normalize_filters(raw: Any, categories: dict[str, Any], names: dict[str, str]) -> dict[str, Any]:
    if not raw:
        return {
            "allowed_categories": [],
            "excluded_categories": [],
            "allowed_items": [],
            "excluded_items": [],
        }
    if isinstance(raw, list):
        first = raw[0] if raw else {}
        return {
            "allowed_categories": resolve_ids(first.get("Filter") or first.get("allowedCategories") or [], categories, names),
            "excluded_categories": resolve_ids(first.get("ExcludedFilter") or first.get("excludedCategories") or [], categories, names),
            "allowed_items": resolve_ids(first.get("allowedItems") or [], categories, names),
            "excluded_items": resolve_ids(first.get("excludedItems") or [], categories, names),
        }
    return {
        "allowed_categories": resolve_ids(raw.get("allowedCategories") or raw.get("Filter") or [], categories, names),
        "excluded_categories": resolve_ids(raw.get("excludedCategories") or raw.get("ExcludedFilter") or [], categories, names),
        "allowed_items": resolve_ids(raw.get("allowedItems") or [], categories, names),
        "excluded_items": resolve_ids(raw.get("excludedItems") or [], categories, names),
    }


def pair_layout(pockets: list[dict[str, Any]], layout: list[dict[str, Any]] | None) -> str:
    if not layout:
        return "missing"
    if len(layout) != len(pockets):
        return "count_mismatch"
    if all(
        layout[i].get("width") == pockets[i]["columns"] and layout[i].get("height") == pockets[i]["rows"]
        for i in range(len(pockets))
    ):
        for index, pocket in enumerate(pockets):
            cell = layout[index]
            pocket["row"] = cell.get("row")
            pocket["col"] = cell.get("col")
        return "index"
    unused = list(range(len(layout)))
    for pocket in pockets:
        match = next(
            (
                idx
                for idx in unused
                if layout[idx].get("width") == pocket["columns"] and layout[idx].get("height") == pocket["rows"]
            ),
            None,
        )
        if match is None:
            return "size_mismatch"
        unused.remove(match)
        pocket["row"] = layout[match].get("row")
        pocket["col"] = layout[match].get("col")
        pocket["layout_index"] = match
    return "size"


def spt_items(payload: Any) -> dict[str, Any] | None:
    if not isinstance(payload, dict) or not payload:
        return None
    sample = next(iter(payload.values()))
    if isinstance(sample, dict) and ("_props" in sample or "_id" in sample):
        return payload
    return None


def tarkov_bundle(payload: Any) -> tuple[dict[str, Any], dict[str, Any]] | None:
    if not isinstance(payload, dict):
        return None
    data = payload.get("data", payload)
    if isinstance(data, dict) and isinstance(data.get("items"), dict):
        return data["items"], data.get("itemCategories") or {}
    return None


def translation_map(payload: Any) -> dict[str, str]:
    if not isinstance(payload, dict):
        return {}
    data = payload.get("data", payload)
    return data if isinstance(data, dict) else {}


def item_name(item_id: str, raw_name: str | None, translations: dict[str, str]) -> str:
    for key in (f"{item_id} Name", f"{item_id} ShortName"):
        if key in translations:
            return translations[key]
    return raw_name or item_id


def convert_spt_item(
    item_id: str,
    item: dict[str, Any],
    layouts: dict[str, Any],
    translations: dict[str, str],
) -> dict[str, Any] | None:
    props = item.get("_props") or {}
    grids = props.get("Grids") or []
    if not grids:
        return None
    parent = item.get("_parent")
    if parent != VEST_PARENT and not props.get("RigLayoutName"):
        return None
    pockets = []
    raw_ids = []
    for index, grid in enumerate(grids, start=1):
        grid_props = grid.get("_props") or {}
        columns = int(grid_props.get("cellsH") or 0)
        rows = int(grid_props.get("cellsV") or 0)
        if columns < 1 or rows < 1:
            continue
        raw_ids.append(pocket_id(index, grid.get("_name")))
        pockets.append(
            {
                "id": "",
                "source_name": grid.get("_name"),
                "columns": columns,
                "rows": rows,
                "filters": normalize_filters(grid_props.get("filters"), {}, translations),
            }
        )
    if not pockets:
        return None
    for pocket, pid in zip(pockets, unique_ids(raw_ids)):
        pocket["id"] = pid
    pairing = pair_layout(pockets, layouts.get(item_id))
    slots = []
    for slot in props.get("Slots") or []:
        slot_props = slot.get("_props") or {}
        filters = (slot_props.get("filters") or [{}])[0]
        slots.append(
            {
                "name": slot.get("_name"),
                "required": slot.get("_required"),
                "allowed": resolve_ids(filters.get("Filter") or [], {}, translations),
            }
        )
    return {
        "id": item_id,
        "name": item_name(item_id, item.get("_name"), translations),
        "source": "spt",
        "rig_layout_name": props.get("RigLayoutName") or None,
        "width": props.get("Width"),
        "height": props.get("height") or props.get("Height"),
        "tetris_pockets": tetris_pockets(pockets),
        "layout_pairing": pairing,
        "pockets": pockets,
        "armor_slots": slots,
        "blocks_armor_vest": props.get("BlocksArmorVest"),
    }


def convert_tarkov_item(
    item: dict[str, Any],
    categories: dict[str, Any],
    layouts: dict[str, Any],
    translations: dict[str, str],
) -> dict[str, Any] | None:
    if "rig" not in (item.get("types") or []):
        return None
    props = item.get("properties") or {}
    grids = props.get("grids") or []
    if not grids:
        return None
    pockets = []
    raw_ids = []
    for index, grid in enumerate(grids, start=1):
        columns = int(grid.get("width") or 0)
        rows = int(grid.get("height") or 0)
        if columns < 1 or rows < 1:
            continue
        raw_ids.append(f"pocket_{index}")
        pockets.append(
            {
                "id": "",
                "source_name": str(index),
                "columns": columns,
                "rows": rows,
                "filters": normalize_filters(grid.get("filters"), categories, translations),
            }
        )
    if not pockets:
        return None
    for pocket, pid in zip(pockets, unique_ids(raw_ids)):
        pocket["id"] = pid
    item_id = item.get("id")
    pairing = pair_layout(pockets, layouts.get(item_id))
    slots = []
    for slot in props.get("armorSlots") or []:
        slots.append(
            {
                "name": slot.get("nameId") or slot.get("name"),
                "zones": slot.get("zones") or [],
                "allowed_plates": resolve_ids(slot.get("allowedPlates") or [], categories, translations),
                "locked": "allowedPlates" not in slot,
                "class": slot.get("class"),
                "durability": slot.get("durability"),
            }
        )
    return {
        "id": item_id,
        "name": item_name(item_id, item.get("normalizedName") or item.get("name"), translations),
        "normalized_name": item.get("normalizedName"),
        "source": "tarkov.dev",
        "rig_layout_name": None,
        "width": item.get("width"),
        "height": item.get("height"),
        "tetris_pockets": tetris_pockets(pockets),
        "layout_pairing": pairing,
        "pockets": pockets,
        "armor_slots": slots,
        "armor_class": props.get("class"),
        "capacity": props.get("capacity"),
    }


def convert_payload(
    payload: Any,
    layouts: dict[str, Any] | None = None,
    translations: dict[str, str] | None = None,
    query: str | None = None,
) -> dict[str, Any]:
    layouts = layouts or {}
    translations = translations or {}
    converted = []
    spt = spt_items(payload)
    tarkov = tarkov_bundle(payload)
    if spt:
        for item_id, item in spt.items():
            if isinstance(item, dict):
                record = convert_spt_item(item_id, item, layouts, translations)
                if record:
                    converted.append(record)
        source = "spt"
    elif tarkov:
        items, categories = tarkov
        for item in items.values():
            record = convert_tarkov_item(item, categories, layouts, translations)
            if record:
                converted.append(record)
        source = "tarkov.dev"
    else:
        raise ValueError("Unrecognized item database. Pass SPT items.json or tarkov.dev /regular/items JSON.")
    if query:
        needle = query.lower()
        converted = [
            record
            for record in converted
            if needle in (record.get("id") or "").lower()
            or needle in (record.get("name") or "").lower()
            or needle in (record.get("normalized_name") or "").lower()
            or needle in (record.get("rig_layout_name") or "").lower()
        ]
    converted.sort(key=lambda record: (record.get("name") or "", record.get("id") or ""))
    missing_layout = sum(1 for record in converted if record["layout_pairing"] == "missing")
    return {
        "source": source,
        "count": len(converted),
        "missing_layout": missing_layout,
        "notes": [
            "tetris_pockets is the live Lua format: id:COLUMNSxROWS.",
            "Pocket row/col come from tarkov-dev item-grids.json when present.",
            "Layout order often differs from the grids array; pairing is by index or size.",
            "tarkov.dev JSON does not include SPT RigLayoutName or Unity prefab coordinates.",
            "Half-cell layout coordinates are preserved for later UI mocks.",
        ],
        "rigs": converted,
    }


def write_ltx(path: Path, result: dict[str, Any]) -> None:
    lines = ["; Generated by tools/spt_rig_convert/convert.py", "; Sidecar JSON keeps layout, filters, and armor slots.", ""]
    for rig in result["rigs"]:
        section = ID_SAFE.sub("_", rig.get("normalized_name") or rig["id"]).strip("_").lower()
        lines.append(f"![tetris_rig_{section}]")
        lines.append(f"; {rig.get('name')} ({rig['id']})")
        lines.append(f"tetris_pockets = {rig['tetris_pockets']}")
        lines.append("")
    path.write_text("\n".join(lines), encoding="utf-8")


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--items", type=Path, help="SPT items.json or tarkov.dev items JSON")
    parser.add_argument("--grids", type=Path, help="Optional item-grids.json with pocket row/col")
    parser.add_argument("--names", type=Path, help="Optional tarkov.dev items_en.json translations")
    parser.add_argument("--fetch", action="store_true", help="Download public tarkov.dev items and item-grids.json")
    parser.add_argument("--cache", type=Path, default=Path(__file__).resolve().parent / ".cache")
    parser.add_argument("--query", help="Filter by id, name, or RigLayoutName")
    parser.add_argument("--out", type=Path, help="Write converted JSON here")
    parser.add_argument("--ltx", type=Path, help="Also write LTX tetris_pockets snippets")
    parser.add_argument("--pockets-only", action="store_true", help="Print only tetris_pockets lines")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv or sys.argv[1:])
    items_path = args.items
    grids_path = args.grids
    names_path = args.names
    if args.fetch:
        args.cache.mkdir(parents=True, exist_ok=True)
        items_path = args.cache / "items.json"
        grids_path = args.cache / "item-grids.json"
        names_path = args.cache / "items_en.json"
        download(ITEMS_URL, items_path)
        download(GRIDS_URL, grids_path)
        download(ITEMS_EN_URL, names_path)
    if not items_path:
        raise SystemExit("Pass --items PATH or --fetch.")
    payload = load_json(items_path)
    layouts = load_json(grids_path) if grids_path else {}
    translations = translation_map(load_json(names_path)) if names_path else {}
    result = convert_payload(payload, layouts, translations, args.query)
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(json.dumps(result, indent=2), encoding="utf-8")
    if args.ltx:
        write_ltx(args.ltx, result)
    if args.pockets_only:
        for rig in result["rigs"]:
            print(f"{rig['id']}\t{rig['tetris_pockets']}")
    elif not args.out:
        json.dump(result, sys.stdout, indent=2)
        print()
    else:
        print(f"converted {result['count']} rigs from {result['source']}; missing layout {result['missing_layout']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
