#!/usr/bin/env python3
import json
import unittest
from pathlib import Path

from convert import convert_payload, load_json, tetris_pockets

FIXTURES = Path(__file__).resolve().parent / "fixtures"


class ConvertTests(unittest.TestCase):
    def test_spt_grids_become_tetris_pockets(self):
        result = convert_payload(
            load_json(FIXTURES / "spt_items.json"),
            load_json(FIXTURES / "item-grids.json"),
        )
        self.assertEqual(result["source"], "spt")
        self.assertEqual(result["count"], 1)
        rig = result["rigs"][0]
        self.assertEqual(rig["tetris_pockets"], "pocket_1:1x3,pocket_2:2x2")
        self.assertEqual(rig["rig_layout_name"], "TV-110")
        self.assertEqual(rig["armor_slots"][0]["name"], "Front_plate")
        self.assertEqual(rig["pockets"][0]["filters"]["excluded_categories"][0]["id"], "5448bf274bdc2dfc2f8b456a")
        self.assertEqual(rig["layout_pairing"], "index")
        self.assertEqual(rig["pockets"][0]["col"], 1)
        self.assertEqual(rig["pockets"][1]["row"], 3)

    def test_tarkov_layout_pairs_by_size_when_order_differs(self):
        result = convert_payload(
            load_json(FIXTURES / "tarkov_items.json"),
            load_json(FIXTURES / "item-grids.json"),
            {"544a5caa4bdc2d1a388b4568 Name": "Crye Precision AVS plate carrier (Ranger Green)"},
            "avs",
        )
        rig = result["rigs"][0]
        self.assertEqual(rig["name"], "Crye Precision AVS plate carrier (Ranger Green)")
        self.assertEqual(rig["tetris_pockets"], "pocket_1:1x2,pocket_2:2x2")
        self.assertEqual(rig["layout_pairing"], "size")
        self.assertEqual(rig["pockets"][0]["row"], 0)
        self.assertEqual(rig["pockets"][1]["col"], 0.5)
        self.assertEqual(rig["pockets"][0]["filters"]["allowed_categories"][0]["name"], "item")
        self.assertEqual(rig["armor_slots"][0]["name"], "Front_plate")

    def test_pocket_ids_stay_lua_safe(self):
        self.assertEqual(
            tetris_pockets([{"id": "pocket_1", "columns": 1, "rows": 2}]),
            "pocket_1:1x2",
        )


if __name__ == "__main__":
    unittest.main()
