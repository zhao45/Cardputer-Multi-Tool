from __future__ import annotations

import os
import unittest
import uuid

from cardputer_bridge.single_instance import SingleInstance


@unittest.skipUnless(os.name == "nt", "Windows named mutex test")
class SingleInstanceTests(unittest.TestCase):
    def test_second_instance_with_same_name_is_rejected(self) -> None:
        name = f"Local\\CardputerVoiceTNTBridgeTest-{uuid.uuid4()}"
        first = SingleInstance(name)
        second = SingleInstance(name)

        try:
            self.assertTrue(first.acquire())
            self.assertFalse(second.acquire())
        finally:
            second.release()
            first.release()


if __name__ == "__main__":
    unittest.main()
