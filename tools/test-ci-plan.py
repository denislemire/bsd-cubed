# SPDX-License-Identifier: BSD-2-Clause
import unittest
from ci_plan import route


class Routing(unittest.TestCase):
    def test_routine(self):
        for path in ['docs/packages.json', 'docs/STATUS.md', '.agents/skills/example/SKILL.md']:
            self.assertEqual(route('', False, [path], set()), {'checks-only': True})
        for path in ['src/main.c', 'tests/native.c', 'packaging/freebsd/gdm51/Makefile']:
            self.assertEqual(route('', False, ['README.md', path], set()), {'native-tests': True})

    def test_explicit(self):
        names = {'nautilus', 'gdm', 'bsd-cubed', 'consolekit2'}
        for targets in ['nautilus', 'gdm nautilus', 'bsd-cubed', 'bsd-cubed gdm']:
            self.assertEqual(route(targets, False, ['src/main.c'], names), {'native-tests': False})
        self.assertEqual(route('', True, [], names), {'native-tests': False})
        for targets in [' ', 'typo', 'gdm typo', 'consolekit2']:
            with self.assertRaises(ValueError):
                route(targets, False, [], names)
        with self.assertRaises(ValueError):
            route('gdm', True, [], names)


if __name__ == '__main__':
    unittest.main()
