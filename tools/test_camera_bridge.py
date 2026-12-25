import http.server
import threading
import unittest
import urllib.error
import urllib.request

from camera_bridge import make_handler


class Device(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.end_headers()
        self.wfile.write(self.path.encode())

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        self.send_response(409 if self.path.endswith("busy") else 200)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, format, *args):
        pass


class BridgeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.device = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Device)
        cls.bridge = http.server.ThreadingHTTPServer(
            ("127.0.0.1", 0), make_handler(f"http://127.0.0.1:{cls.device.server_port}")
        )
        cls.threads = []
        for server in (cls.device, cls.bridge):
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            cls.threads.append(thread)
        cls.url = f"http://127.0.0.1:{cls.bridge.server_port}"

    @classmethod
    def tearDownClass(cls):
        for server in (cls.bridge, cls.device):
            server.shutdown()
            server.server_close()
        for thread in cls.threads:
            thread.join()

    def test_dashboard_and_frame_forwarding(self):
        with urllib.request.urlopen(self.url + "/") as response:
            self.assertEqual(response.read(), b"/")
        request = urllib.request.Request(self.url + "/api/camera", data=b'{"action":"frame"}',
                                         headers={"Content-Type": "application/json"})
        with urllib.request.urlopen(request) as response:
            self.assertEqual(response.read(), b'{"action":"frame"}')

    def test_device_errors_are_preserved(self):
        request = urllib.request.Request(self.url + "/api/camera/busy", data=b"{}")
        with self.assertRaises(urllib.error.HTTPError) as error:
            urllib.request.urlopen(request)
        self.assertEqual(error.exception.code, 409)


if __name__ == "__main__":
    unittest.main()
