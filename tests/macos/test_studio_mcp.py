"""Run with python3 tests/macos/test_studio_mcp.py."""
import importlib.util
from pathlib import Path
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[2] / "resources/mcp/bambu_studio.py"
spec = importlib.util.spec_from_file_location("studio_mcp", SCRIPT)
mcp = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mcp)


class StudioMcpTests(unittest.TestCase):
    def call(self, tool, args):
        return mcp.answer({"jsonrpc": "2.0", "id": 3, "method": "tools/call",
                           "params": {"name": tool, "arguments": args}}, Path("/unused"))["result"]

    def test_invalid_writes_are_never_dispatched(self):
        with patch.object(mcp, "studio") as bridge:
            for tool, args in [
                ("control_print_job", {"device_id": "d", "action": "cancel"}),
                ("update_spool", {"spool_id": "1", "patch": {}}),
                ("update_spool", {"spool_id": "1", "patch": {"net_weight": True}}),
                ("update_spool", {"spool_id": "1", "patch": {"color_code": "invalid"}}),
                ("rename_printer", {"device_id": "d", "name": "n", "url": "extra"}),
                ("submit_print_job", {"plan": []}),
            ]:
                with self.subTest(tool=tool, args=args):
                    self.assertTrue(self.call(tool, args)["isError"])
            bridge.assert_not_called()

    def test_edit_and_readback_are_separate(self):
        with patch.object(mcp, "studio", return_value={"state": "queued"}) as bridge:
            result = self.call("update_spool", {"spool_id": "x", "patch": {"net_weight": 500}})
            self.assertIn("queued", result["content"][0]["text"])
            self.assertEqual(bridge.call_count, 1)

    def test_missing_studio_is_a_tool_error(self):
        self.assertTrue(self.call("list_printers", {})["isError"])


if __name__ == "__main__":
    unittest.main()
