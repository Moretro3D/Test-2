#!/usr/bin/env python3
"""Simulation de la logique actuelle de boxExtra, pas un test du firmware."""
import unittest
from dataclasses import dataclass

@dataclass(frozen=True)
class Capture:
    dex: int = 183
    shiny: bool = False
    sent: bool = False
    profile: bool = False
    additional: bool = False

def visible_extra(entry, index, captures, shiny_tab=False, caught=True,
                  legacy_sent=False, legacy_shiny=False):
    if entry.sent or entry.shiny != shiny_tab:
        return False
    if entry.profile or entry.additional:
        return True
    if not caught:
        return False
    if legacy_sent or entry.shiny != legacy_shiny:
        return True
    return any(not c.additional and c.dex == entry.dex and c.shiny == entry.shiny
               for c in captures[:index])

def count(captures, shiny_tab=False, caught=True, legacy_sent=False, legacy_shiny=False):
    legacy = int(caught and not legacy_sent and legacy_shiny == shiny_tab)
    return legacy + sum(visible_extra(c, i, captures, shiny_tab, caught,
                                     legacy_sent, legacy_shiny)
                        for i, c in enumerate(captures))

class BoxTests(unittest.TestCase):
    def test_new_duplicate_after_upgrade(self):
        self.assertEqual(count([Capture(additional=True)]), 2)
    def test_new_duplicate_with_modern_first(self):
        self.assertEqual(count([Capture(), Capture(additional=True)]), 2)
    def test_two_new(self):
        self.assertEqual(count([Capture(), Capture()]), 2)
    def test_three_new(self):
        self.assertEqual(count([Capture()] * 3), 3)
    @unittest.expectedFailure
    def test_legacy_plus_new(self):
        self.assertEqual(count([Capture()]), 2)
    @unittest.expectedFailure
    def test_legacy_plus_two_new(self):
        self.assertEqual(count([Capture()] * 2), 3)
    def test_normal_and_shiny(self):
        captures = [Capture(), Capture(shiny=True)]
        self.assertEqual(count(captures, legacy_shiny=True), 1)
        self.assertEqual(count(captures, shiny_tab=True, legacy_shiny=True), 1)
    def test_sent_not_displayed(self):
        self.assertEqual(count([Capture(sent=True)], legacy_sent=True), 0)

if __name__ == "__main__":
    unittest.main(verbosity=2)
