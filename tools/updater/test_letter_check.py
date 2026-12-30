"""py -3 -m unittest test_letter_check (in tools/updater) -- which deliveries need a letter of their own."""
import unittest

from letter_check import judge


def manifest(build='1.75', patch=None, **files):
    names = {'dll': 'ts/cl_dlls/client.dll', 'log': 'CHANGELOG.txt', 'bot': 'rcbot/botprofiles/101.rld', 'note': 'menu.dll.patch', 'letter': 'ts/h9_patch.txt',
             'shadow': 'ts/h9_shadow.txt'}
    m = {'build': build, 'files': [{'path': names[k], 'sha256': v} for k, v in files.items()], 'seeds': []}
    if patch:
        m['patch'] = patch
    return m


class LetterCheck(unittest.TestCase):
    def code(self, new, live):
        return judge(new, live)[0]

    def test_the_same_version_with_other_game_files_stops(self):
        code, text = judge(manifest(patch='b', dll='2', shadow='2'), manifest(patch='b', dll='1', shadow='1'))
        self.assertEqual(code, 3)
        self.assertIn('ts/cl_dlls/client.dll', text)
        self.assertEqual(self.code(manifest(dll='2', shadow='1'), manifest(dll='1')), 3, 'without letters too')

    def test_a_patch_under_the_same_letter_needs_its_number(self):
        live = manifest(patch='b', dll='1', shadow='1')
        code, text = judge(manifest(patch='b', dll='2', shadow='1'), live)
        self.assertEqual(code, 4)
        self.assertIn('h9_shadow.txt', text)
        self.assertEqual(self.code(manifest(patch='b', dll='2'), manifest(patch='b', dll='1')), 4, 'none at all')
        self.assertEqual(self.code(manifest(patch='b', dll='1', shadow='2'), live), 0, 'the number alone changes no game file')
        self.assertEqual(self.code(manifest(patch='c', dll='2', shadow='1'), live), 0, 'a new letter counts from none by itself')

    def test_a_file_more_or_less_is_a_change(self):
        self.assertEqual(self.code(manifest(patch='b', dll='1', log='1', shadow='1'), manifest(patch='b', log='1')), 3)
        self.assertEqual(self.code(manifest(patch='b', log='1', shadow='1'), manifest(patch='b', dll='1', log='1')), 3)

    def test_the_next_letter_and_the_next_build_go_through(self):
        live = manifest(patch='b', dll='1')
        self.assertEqual(self.code(manifest(patch='c', dll='2'), live), 0)
        self.assertEqual(self.code(manifest('1.76', dll='2'), live), 0)
        self.assertEqual(self.code(manifest('1.100', dll='2'), manifest('1.99', patch='z', dll='1')), 0, 'by number, not by text')
        self.assertEqual(self.code(manifest(patch='a', dll='2'), manifest(dll='1')), 0, 'the first letter')

    def test_an_older_version_stops(self):
        self.assertEqual(self.code(manifest(patch='a', dll='2'), manifest(patch='b', dll='1')), 3)
        self.assertEqual(self.code(manifest(dll='2'), manifest(patch='b', dll='1')), 3, 'the letter was dropped')
        self.assertEqual(self.code(manifest('1.74', dll='2'), manifest(dll='1')), 3)

    def test_what_changes_by_itself_does_not_count(self):
        self.assertEqual(self.code(manifest(patch='b', dll='1', log='2', bot='2', note='2', letter='2'),
                                   manifest(patch='b', dll='1', log='1', bot='1', note='1', letter='1')), 0)


if __name__ == '__main__':
    unittest.main()
