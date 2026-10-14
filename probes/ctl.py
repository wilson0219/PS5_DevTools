# ctl.py COMMAND [ARG]: one command to ps5vkctl (port 9111).
import socket, sys, os
env = dict(l.strip().split("=", 1) for l in open(os.path.join(os.path.dirname(__file__), "../../PS5_DevLoop/.env")) if "=" in l)
s = socket.create_connection((env["PS5_HOST"], 9111), timeout=60)
s.sendall((" ".join(sys.argv[1:]) + "\n").encode())
out = b""
while True:
    b = s.recv(4096)
    if not b: break
    out += b
print(out.decode().strip())
