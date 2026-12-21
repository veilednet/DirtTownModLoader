"""Offline format-2 tests for the staging2 additions. No game installation required."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from dt_check import check_mod


class StagingFormat(unittest.TestCase):
    def check(self, manifest="", item=""):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            (root/"mod.toml").write_text(
                'format=2\nid="example"\nname="Test"\nversion=1\n[[item]]\nid="scoop"\nfile="test.toml"\n' + manifest)
            (root/"test.toml").write_text('name="Scoop"\n[[body]]\nname="shell"\n' + item)
            return "\n".join(check_mod(folder).errors)

    def test_attachment(self):
        self.assertEqual(self.check('[[requires]]\nid="carrier"\nmin_version=2', '[hooks]\n[bucket]'), "")
        self.assertIn("needs [hooks]", self.check(item="[bucket]"))
        self.assertIn("incomplete", self.check(item="[hooks]\n[bucket]\nfloor_y=0"))
        jaw = '[[body]]\nname="second"\n[hooks]\n[[joint]]\nname="pin"\nkind="hinge"\nparent="shell"\nchild="second"\n'
        self.assertEqual(self.check(item=jaw + '[[control]]\nname="close"\nkind="press"'), "")
        self.assertIn("kind = 'select'", self.check(item=jaw + '[[control]]\nname="range"\nkind="select"'))
        self.assertIn("choose either", self.check(item="[hooks]\n[s_pins]"))
        self.assertIn("no [scripts] cab", self.check(item='[hooks]\n[scripts]\ncab="cab.luau"'))
        self.assertIn("cannot be combined", self.check(item="[hooks]\n[bracket]"))

    def test_rows_from_the_games_examples(self):
        pin = '[s_pins]\n[[body]]\nname="jaw"\n[[joint]]\nname="pin"\nkind="hinge"\nparent="shell"\nchild="jaw"\n[[ram]]\nname="r"\njoint="pin"\nask="close.value"\n[[control]]\nname="close"\n'
        self.assertEqual(self.check(item=pin), "")
        self.assertIn("name no pump", self.check(item=pin.replace('joint="pin"\nask', 'joint="pin"\npump="p"\nask')))
        self.assertNotIn("left axle eye", self.check(item='[[recovery]]\nname="left axle eye"'))
        self.assertIn("needs the seat or a run", self.check(item='[[engine]]\nname="e"'))
        self.assertNotIn("needs the seat", self.check(item='[[engine]]\nname="e"\nrun="start.value"'))

    def test_trailer(self):
        axle = '[wheels]\nbrake_torque=1\n[[axle]]\nname="rear"\nbody="shell"\nmount="tyre"\n'
        self.assertEqual(self.check(item="[tow_eye]\n" + axle), "")
        self.assertIn("was replaced by [tow_eye]", self.check(item="[drawbar]\n" + axle))
        self.assertIn("needs an [[axle]]", self.check(item="[tow_eye]"))
        self.assertIn("cannot be combined with [[seat]]", self.check(item="[tow_eye]\n[[seat]]\nname=\"s\"\n" + axle))
        self.assertIn('mount = "tyre"', self.check(item="[tow_eye]\n" + axle.replace('"tyre"', '"strut"')))
        self.assertIn("exactly 1", self.check(item="[tow_eye]\n" + axle + axle.split("brake_torque=1\n")[1].replace("rear", "front")))
        self.assertIn("needs [tow_eye]", self.check(item='[[ram]]\nname="jack"\npump="outlets"'))

    def test_preview_and_values(self):
        self.assertIn("remove needs_build", self.manifest_top('needs_build="1"'))
        self.assertIn("needs a [scripts] step", self.check(item='[[value]]\nname="level"'))

    def manifest_top(self, line):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            (root/"mod.toml").write_text(line + '\nformat=2\nid="example"\nname="Test"\n[[item]]\nid="scoop"\nfile="test.toml"\n')
            (root/"test.toml").write_text('name="Scoop"\n[[body]]\nname="shell"\n')
            return "\n".join(check_mod(folder).errors)

    def test_staging3_root(self):
        self.assertIn("omit origin", self.check(item="origin=[0,0,0]"))
        self.assertNotIn("omit origin", self.check(item='[[body]]\nname="bed"\norigin=[0,1,2]'))

    def test_dependencies(self):
        self.assertIn("cannot require itself", self.check('[[requires]]\nid="example"'))
        self.assertIn("duplicate requirement", self.check('[[requires]]\nid="truck"\n[[requires]]\nid="truck"'))
        self.assertIn("min_version", self.check('[[requires]]\nid="truck"\nmin_version="2"'))

    def test_bracket_and_voice(self):
        self.assertIn("needs a [[seat]]", self.check(item="[bracket]"))
        self.assertIn("choose either", self.check(item="[[bed_voice]]\n[[ram_voice]]"))


if __name__ == "__main__":
    unittest.main()
