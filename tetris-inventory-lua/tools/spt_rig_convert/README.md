# SPT rig converter

Turns SPT or Tarkov rig grid data into this mod's `tetris_pockets` format.

The live Lua parser in `gamedata/scripts/z_tetris_backpack_inventory.script` accepts `id:COLUMNSxROWS` entries. Extra Tarkov facts stay in the sidecar JSON: pocket row/col, filters, armor slots, and item size.

## Run

From the Lua repo root:

```
python tools/spt_rig_convert/convert.py --fetch --query jpc --out tools/spt_rig_convert/.cache/jpc.json --ltx tools/spt_rig_convert/.cache/jpc.ltx
```

`--fetch` downloads:

- `https://json.tarkov.dev/regular/items`
- `https://json.tarkov.dev/regular/items_en`
- tarkov-dev `src/data/item-grids.json`

A local SPT database works too:

```
python tools/spt_rig_convert/convert.py --items PATH\items.json --grids tools/spt_rig_convert/.cache/item-grids.json --query tv-110 --pockets-only
```

`--items` accepts SPT `templates/items.json` or the tarkov.dev items JSON.

## Tests

```
python tools/spt_rig_convert/test_convert.py
```

## What is missing without a live SPT install

- SPT `RigLayoutName` and Unity rig-layout prefab coordinates
- SPT-only or modded item templates
- A local `items.json` dump

Public tarkov.dev JSON still supplies pocket sizes, filters, armor slots, and the community `item-grids.json` arrangement for many, not all, rigs.
