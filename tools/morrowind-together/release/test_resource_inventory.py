import tempfile
import unittest
from pathlib import Path
from resource_inventory import inventory

class ResourceInventoryTest(unittest.TestCase):
    def test_hash_order_and_missing(self):
        with tempfile.TemporaryDirectory() as work:
            a, b = Path(work)/"a", Path(work)/"b"
            a.mkdir(); b.mkdir()
            (a/"script.lua").write_bytes(b"one")
            (b/"mesh.nif").write_bytes(b"two")
            snapshot = inventory([a,b])
            self.assertEqual(snapshot, inventory([a,b]))
            self.assertNotEqual(snapshot, inventory([b,a]))
            (a/"script.lua").write_bytes(b"two")
            self.assertNotEqual(snapshot, inventory([a,b]))
            (b/"mesh.nif").unlink()
            self.assertEqual(inventory([a,b])["roots"][1], [])
    def test_symlink_rejected(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root/"target").write_bytes(b"data")
            try:
                (root/"link").symlink_to(root/"target")
            except OSError:
                self.skipTest("symlink not available")
            with self.assertRaises(ValueError):
                inventory([root])

if __name__ == "__main__":
    unittest.main()
