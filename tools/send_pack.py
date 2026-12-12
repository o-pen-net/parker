"""Send a song pack to the garage over Wi-Fi (see include/sound_pack.h).

  python3 tools/send_pack.py <garage address> [dist/songs.pack] [--bind <this computer's address on the Wi-Fi>]

Hold both pads together for five seconds first. This tool asks the unlocked garage to accept one pack on port 7778.
The garage checks the whole pack in memory before replacing the old songs. Keep power on until DONE. If memory is
short, use a smaller pack or install over USB.
Progress is also written to send_progress.txt next to the pack (done / total bytes, rate, time left)."""
import hashlib, json, socket, struct, sys, time, urllib.parse, urllib.request
from pathlib import Path
HERE = Path(__file__).resolve().parent

def main(connect=socket.create_connection):
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    port = int(sys.argv[sys.argv.index("--port") + 1]) if "--port" in sys.argv else 7778      # tests: another port, no switch
    cut = int(sys.argv[sys.argv.index("--cut-after") + 1]) if "--cut-after" in sys.argv else 0      # tests: break off after this many bytes
    args = [a for a in args if a not in (str(port), str(cut))] if ("--port" in sys.argv or "--cut-after" in sys.argv) else args
    bind = sys.argv[sys.argv.index("--bind") + 1] if "--bind" in sys.argv else None
    if bind: args = [a for a in args if a != bind]
    host = args[0]
    path = Path(args[1]) if len(args) > 1 else HERE.parent / "dist" / "songs.pack"
    data = path.read_bytes()
    magic, version, count, total = struct.unpack_from("<IHHI", data, 0)
    assert magic == 0x5053474D and version == 2 and total == len(data), "not a song pack (version 2)"
    sha = hashlib.sha256(data[:12] + data[44:44 + 32 * count] + data[4096:]).hexdigest()
    assert bytes.fromhex(sha) == data[12:44], "the pack's own checksum does not match its contents"
    def source():
        return (bind, 0) if bind else None
    def post(p):
        opener = urllib.request.build_opener()
        if bind:
            import http.client
            class H(urllib.request.HTTPHandler):
                def http_open(self, r): return self.do_open(lambda h, **k: http.client.HTTPConnection(h, source_address=(bind, 0), **k), r)
            opener = urllib.request.build_opener(H)
        with opener.open(f"http://{host}/control-key", timeout=8) as response:
            key = response.read(33).decode("ascii")
        if len(key) != 32 or any(c not in "0123456789abcdefABCDEF" for c in key):
            raise ValueError("Check the garage address and its Wi-Fi connection.")
        req = urllib.request.Request(f"http://{host}/{p}", data=b"", method="POST", headers={"X-Garage": key})
        with opener.open(req, timeout=8) as response:
            return response.status
    print(f"pack: {path.name}, {count} songs, {total} bytes; garage: {host}")
    if "--port" not in sys.argv:
        print("Unlock the workshop first by holding both pads together for 5 seconds.")
        post("switch/" + urllib.parse.quote("Songs: accept a new pack") + "/turn_on")
        time.sleep(0.6)
    s = connect((host, port), timeout=15, source_address=source())
    s.sendall(f"MGUP {total} {sha}\n".encode())
    s.sendall(data[:4096])
    f = s.makefile("rb")
    line = f.readline().decode().strip()
    if line != "OK":
        print("Parker said:", line or "(nothing)"); return 1
    print("Parker is receiving the pack. Keep the power on until DONE.")
    t0 = time.time(); sent = 4096; prog = path.parent / "send_progress.txt"
    s.settimeout(180)
    while sent < total:
        n = s.send(data[sent:sent + 16384]); sent += n
        if cut and sent >= cut:
            print("test: breaking off after", sent, "bytes"); s.close(); return 2
        el = time.time() - t0; rate = (sent - 4096) / el if el > 0 else 0
        prog.write_text(f"sending {sent} / {total} bytes ({sent * 100 // total} %), {rate / 1000:.0f} kB/s, about {(total - sent) / rate if rate else 0:.0f} s left\n")
    prog.write_text(f"all {total} bytes sent in {time.time() - t0:.0f} s; Parker is checking and writing the pack\n")
    last = ""
    while True:
        line = f.readline().decode().strip()
        if not line: break
        last = line
        if not line.startswith("P "): print("Parker said:", line)
        if line == "DONE" or line.startswith("ERR"): break
    prog.write_text(f"finished: {last}\n")
    return 0 if last == "DONE" else 1

if __name__ == "__main__":
    sys.exit(main())
