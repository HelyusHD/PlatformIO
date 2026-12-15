import http.server
import ssl
from pathlib import Path
from functools import partial

ROOT = Path(__file__).resolve().parent

HOST = "0.0.0.0"
PORT = 8002

FIRMWARE_DIR = ROOT / ".pio" / "build" / "esp32dev"

CERT_FILE = ROOT / "certs" / "server_cert.pem"
KEY_FILE = ROOT / "server_key.pem"

handler = partial(
    http.server.SimpleHTTPRequestHandler,
    directory=str(FIRMWARE_DIR)
)

server = http.server.HTTPServer(
    (HOST, PORT),
    handler
)

context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)

context.load_cert_chain(
    certfile=str(CERT_FILE),
    keyfile=str(KEY_FILE)
)

server.socket = context.wrap_socket(
    server.socket,
    server_side=True
)

print(f"OTA server running on port {PORT}")
print(f"Serving: {FIRMWARE_DIR}")

server.serve_forever()