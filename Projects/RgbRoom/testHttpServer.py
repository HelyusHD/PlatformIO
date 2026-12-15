import http.server
import socketserver
import os

PORT = 8000

# Zielordner setzen
os.chdir("./data/webside")

Handler = http.server.SimpleHTTPRequestHandler

with socketserver.TCPServer(("", PORT), Handler) as httpd:
    print(f"Serving at http://localhost:{PORT}")
    httpd.serve_forever()