# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Connector pinouts shared by the Saturn 16 boards, so both ends of every connection come
from one table: the voice-card slots (DIN 41612 type C, rows a and c), the master ribbon and
the output-board ribbon."""

def voice_slot(cs="BUS_CS", ids=("ID0", "ID1", "ID2")):
    """Pin -> net for a voice-card slot. On the card, cs and ids are the card's own nets;
    on the backplane they are the slot's chip select and its ID straps."""
    m = {}
    def rows(nums, net):
        for r in nums:
            for col in "ac": m[f"{col}{r}"] = net
    rows([1, 2], "+15V"); rows([3], "GND"); rows([4, 5], "-15V"); rows([6], "GND"); rows([7], "+5V"); rows([8], "GND")
    m.update({"a9": "BUS_SCK", "c9": "GND", "a10": "BUS_MOSI", "c10": "GND", "a11": cs, "c11": "REPLY",
              "a12": ids[0], "c12": ids[1], "a13": ids[2], "c13": "GND", "a14": "NOISE", "c14": "GND",
              "a15": "UPPER_L", "c15": "UPPER_R", "a16": "GND", "c16": "GND", "a17": "LOWER_L", "c17": "LOWER_R"})
    rows([18], "GND")
    for r in range(19, 32): rows([r], None)
    rows([32], "GND")
    return m

# Master board <-> backplane, 2 x 10 IDC. Names as on the master board (CSOn = card n's select).
MASTER_RIBBON = {"1": "GND", "2": "SCK", "3": "GND", "4": "MOSI", "5": "GND", "6": "REPLY",
                 "7": "CSO0", "8": "CSO1", "9": "CSO2", "10": "CSO3", "11": "CSO4", "12": "CSO5",
                 "13": "CSO6", "14": "CSO7", "15": "GND", "16": "GND", "17": "+5V", "18": "+5V",
                 "19": "GND", "20": "GND"}

# Output board <-> backplane, 2 x 8 IDC
OUTPUT_RIBBON = {"1": "GND", "2": "UPPER_L", "3": "GND", "4": "UPPER_R", "5": "GND", "6": "LOWER_L",
                 "7": "GND", "8": "LOWER_R", "9": "GND", "10": "NOISE", "11": "GND", "12": "GND",
                 "13": "+15V", "14": "-15V", "15": "+15V", "16": "-15V"}
