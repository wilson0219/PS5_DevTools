# run.py ELF [WAIT_S]: send a probe to the ELF loader, then print its log.
import io, os, socket, sys, time
from ftplib import FTP
env = {}
for line in open(os.path.join(os.path.dirname(__file__), "../../PS5_DevLoop/.env")):
    if "=" in line and not line.startswith("#"):
        k, v = line.strip().split("=", 1); env[k] = v
host = os.environ.get("PS5_HOST") or env["PS5_HOST"]
wait = float(sys.argv[2]) if len(sys.argv) > 2 else 3
with socket.create_connection((host, 9021), timeout=10) as s:
    s.sendall(open(sys.argv[1], "rb").read())
time.sleep(wait)
f = FTP(); f.connect(host, int(env.get("FTP_PORT", 2121)), timeout=20); f.login("anonymous", "")
b = io.BytesIO(); f.retrbinary("RETR /data/devtools-probe.log", b.write)
sys.stdout.write(b.getvalue().decode(errors="replace"))
