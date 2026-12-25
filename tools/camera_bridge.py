"""Serve the device dashboard on localhost for browser camera access."""
import argparse
import http.server
import urllib.error
import urllib.parse
import urllib.request


def make_handler(device):
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            self.forward()

        def do_POST(self):
            self.forward()

        def forward(self):
            path = urllib.parse.urlsplit(self.path).path
            if path != "/" and not path.startswith("/api/"):
                self.send_error(404)
                return
            try:
                length = int(self.headers.get("Content-Length", "0"))
            except ValueError:
                self.send_error(400)
                return
            if length < 0 or length > 16384:
                self.send_error(413)
                return
            body = self.rfile.read(length) if self.command == "POST" else None
            request = urllib.request.Request(
                device + self.path, data=body, method=self.command,
                headers={"Content-Type": self.headers.get("Content-Type", "application/json")},
            )
            try:
                response = urllib.request.urlopen(request, timeout=8)
            except urllib.error.HTTPError as error:
                response = error
            except (OSError, urllib.error.URLError):
                self.send_error(502, "Could not reach Pocket Sensei")
                return
            with response:
                content = response.read()
                self.send_response(response.status)
                self.send_header("Content-Type", response.headers.get("Content-Type", "application/octet-stream"))
                self.send_header("Content-Length", str(len(content)))
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                self.wfile.write(content)

        def log_message(self, format, *args):
            pass

    return Handler


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device", default="http://pocket-sensei.local", help="Device dashboard address")
    parser.add_argument("--port", type=int, default=8766)
    args = parser.parse_args()
    url = urllib.parse.urlsplit(args.device)
    if url.scheme != "http" or not url.netloc or url.path not in ("", "/") or url.query or url.fragment:
        parser.error("Use a device address such as http://192.168.1.42")
    with http.server.ThreadingHTTPServer(("127.0.0.1", args.port), make_handler(args.device.rstrip("/"))) as server:
        print(f"Open http://localhost:{args.port}/ and select Camera. Press Ctrl+C to stop.", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
