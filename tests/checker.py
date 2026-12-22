"""Offline format-2 tests for the staging additions. No game installation required."""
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
        self.assertEqual(self.check(item="[tow_eye]\n" + axle + axle.split("brake_torque=1\n")[1].replace("rear", "front")), "")
        self.assertIn("needs [tow_eye]", self.check(item='[[ram]]\nname="jack"\npump="outlets"'))

    WHEEL = ('[[engine]]\nname="e"\n[[seat]]\nname="cab"\n'
             '[[wheel]]\nname="left"\non="shell"\nat=[1,0,0]\nradius=0.5\nwidth=0.3\nstrut={}\n'
             '[[wheel]]\nname="right"\nlike="left"\nat=[-1,0,0]\n'
             '[[motor]]\nname="diesel"\nengine="e"\nout="crank"\nthrottle=1\ntorque=500\n'
             '[[diff]]\nname="axle"\nin="crank"\nout=["left","right"]\n')
    TRACKED = ('[[engine]]\nname="e"\n[[seat]]\nname="cab"\n'
               '[[frame]]\nname="pod"\nparent="shell"\nat=[0,0,0]\nturn={axis=[1,0,0],min_deg=-9,max_deg=9}\nfree={}\n'
               '[[wheel]]\nname="a"\non="pod"\nat=[1,0,1]\nradius=0.3\nwidth=0.3\nstrut={}\n'
               '[[wheel]]\nname="b"\nlike="a"\nat=[1,0,-1]\n'
               '[[track]]\nname="belt"\npath=["a","b"]\n'
               '[[motor]]\nname="diesel"\nengine="e"\nout="crank"\nthrottle=1\ntorque=500\n'
               '[[gear]]\nname="box"\nin="crank"\nout="prop"\nratios=[4,2,1]\n'
               '[[diff]]\nname="final"\nin="prop"\nout=["belt","spare"]\n'
               '[[clutch]]\nname="pto"\nin="spare"\nout="stub"\nengage=1\n'
               '[[brake]]\nname="hold"\non=["stub","belt"]\ntorque=10\nask=1\n')

    def test_running_gear(self):
        self.assertEqual(self.check(item=self.WHEEL), "")
        # "stub" ends at no wheel, so the clutch is refused until something takes it
        self.assertIn("turns nothing", self.check(item=self.TRACKED))
        tracked = self.TRACKED.replace('out=["belt","spare"]', 'out=["belt","stub"]')
        tracked = tracked.replace('[[clutch]]\nname="pto"\nin="spare"\nout="stub"\nengage=1\n', '')
        tracked += '[[gear]]\nname="end"\nin="stub"\nout="c"\nratio=2\n[[wheel]]\nname="c"\nlike="a"\non="shell"\nat=[-1,0,0]\n'
        self.assertEqual(self.check(item=tracked), "")
        self.assertIn("name the track", self.check(item=tracked.replace('on=["stub","belt"]', 'on=["a"]')))

    def test_running_gear_note(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            (root/"mod.toml").write_text('format=2\nid="example"\nname="Test"\n[[item]]\nid="scoop"\nfile="test.toml"\n')
            (root/"test.toml").write_text('name="Car"\n[[body]]\nname="shell"\n' + self.WHEEL)
            notes = check_mod(folder).warnings
        self.assertEqual(len(notes), 1)
        self.assertIn("c0b48cb517ec or later", notes[0])

    def test_running_gear_refusals(self):
        old = '[wheels]\n[[axle]]\nname="rear"\nbody="shell"\n'
        self.assertIn("beside [[axle]]", self.check(item=self.WHEEL + old))
        many = "".join(f'[[wheel]]\nname="w{n}x"\nlike="left"\n' for n in range(31))
        self.assertIn("at most 32", self.check(item=self.WHEEL + many))
        self.assertIn("turns nothing", self.check(item=self.WHEEL.replace('in="crank"', 'in="crankshaft"')))
        self.assertIn("name the track", self.check(item=self.TRACKED.replace('on=["stub","belt"]', 'on=["b"]')))
        self.assertIn("needs [[wheel]]", self.check(item='[[motor]]\nname="m"'))

    def test_trailer_axle_lines(self):
        axle = '[[axle]]\nname="{}"\nbody="shell"\nmount="tyre"\ny=0.5\nz={}\n'
        item = ('[tow_eye]\neye=[0,0.6,4]\nyaw_max_deg=120\n[wheels]\nradius=0.5\n'
                + axle.format("front", 1) + axle.format("middle", 0) + axle.format("rear", -1)
                + '[[control]]\nname="leg"\n')
        self.assertEqual(self.check(item=item), "")
        self.assertIn("mean z", self.check(item=item.replace("z=-1", "z=-2")))
        self.assertIn("radius up", self.check(item=item.replace("y=0.5", "y=0.7", 1)))
        self.assertIn("1 to 170", self.check(item=item.replace("yaw_max_deg=120", "yaw_max_deg=175")))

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
