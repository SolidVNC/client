"""Temporary: finds why a translated program does not get the keyboard."""
import base64, io, os, subprocess, sys, tempfile, time
sys.path.insert(0, os.path.dirname(__file__))
import smoke

def run(*command):
    r = subprocess.run(command, capture_output=True, text=True)
    return (r.stdout + r.stderr).strip()

program, wait = os.path.abspath(sys.argv[1]), float(sys.argv[2])
desktop = smoke.MacDesktop()
server = smoke.Server(); server.start()
with tempfile.TemporaryDirectory() as settings:
    with open(settings + "/recent.txt", "w") as f: f.write(f"127.0.0.1::{server.port}\n")
    with open(settings + "/computers.txt", "w") as f: f.write(f"[smoke test]\naddress = 127.0.0.1::{server.port}\n")
    start = time.time()
    p = subprocess.Popen([program], env=dict(os.environ, SOLIDVNC_CONFIG_DIR=settings), start_new_session=True)
    seen = smoke.eventually(lambda: smoke.shows_logo(desktop.screenshot()), 40)
    print(program, "wait", wait, "logo", seen, round(time.time() - start, 1))
    time.sleep(wait)
    def state(label):
        print("--", label, round(time.time() - start, 1), "front:", run("lsappinfo", "info", "-only", "name,pid", run("lsappinfo", "front")).replace("\n", " "))
    state("before")
    for i in range(4):
        print(run("osascript", "-e", f'tell application "System Events"\nset p to first process whose unix id is {p.pid}\nset frontmost of p to true\ndelay 0.5\nget {{name, frontmost, visible, count of windows}} of p\nend tell'))
        state("set"); time.sleep(1)
    print(run("osascript", "-e", 'tell application "System Events" to get name of every process whose visible is true'))
    print(run("osascript", "-e", 'tell application "System Events" to get {name, value of static texts of windows} of every process whose visible is true')[:1500])
    picture = desktop.screenshot(); picture.thumbnail((900, 900))
    data = io.BytesIO(); picture.save(data, "JPEG", quality=45)
    print("PICTURE " + base64.b64encode(data.getvalue()).decode())
    desktop.key("Return")
    print("connected", bool(smoke.eventually(lambda: server.updates, 8)))
    print(run("lsappinfo", "info", "-app", str(p.pid))[:1500])
    print(run("sample", str(p.pid), "1")[:3500])
    smoke.stop(p)
