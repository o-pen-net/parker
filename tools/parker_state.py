"""Read Parker's readings for a few seconds (its event stream) and print the ones asked for.
  python3 parker_state.py <address> <seconds> <part of a name> [<part of a name> ...] [--bind <network interface>]
Prints, per matching reading, the values seen in order (repeats dropped). Presses nothing."""
import json, subprocess, sys
args = [a for a in sys.argv[1:] if a != "--bind"]
bind = sys.argv[sys.argv.index("--bind") + 1] if "--bind" in sys.argv else None
if bind: args.remove(bind)
host, secs, wants = args[0], args[1], args[2:]
cmd = ["curl", "-s", "-N", "-m", secs] + (["--interface", bind] if bind else []) + [f"http://{host}/events"]
out = subprocess.run(cmd, capture_output=True).stdout.decode(errors="ignore")
seen = {}
for line in out.splitlines():
    if not line.startswith("data"): continue
    try: d = json.loads(line[5:])
    except Exception: continue
    i = d.get("id", "")
    if isinstance(d, dict) and any(w.lower() in i.lower() for w in wants):
        v = str(d.get("state"))
        if not seen.get(i) or seen[i][-1] != v: seen.setdefault(i, []).append(v)
for k, v in seen.items(): print("   ", k, "=", " -> ".join(v[:12]))
if not seen: print("    (nothing matching was reported)")
