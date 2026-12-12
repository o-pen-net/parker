"""Run the real sender over two pipes in test_pack_upload.cpp."""
from io import BytesIO
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import send_pack

# Check the two HTTP requests separately from the transfer itself.
class Page:
    armed = False
    def open(self, request, timeout):
        if request == "http://test/control-key":
            return BytesIO(b"a" * 32)
        assert request.full_url == "http://test/switch/Songs%3A%20accept%20a%20new%20pack/turn_on"
        assert request.get_method() == "POST"
        assert request.get_header("X-garage") == "a" * 32
        self.armed = True
        response = BytesIO()
        response.status = 200
        return response

page = Page()
send_pack.urllib.request.build_opener = lambda: page
send_pack.time.sleep = lambda seconds: None

class Pipes:
    def __init__(self, *args, **kwargs):
        assert page.armed
        self.out = sys.__stdout__.buffer

    def send(self, data):
        n = self.out.write(data)
        self.out.flush()
        return n

    sendall = send
    def makefile(self, mode): return sys.stdin.buffer
    def settimeout(self, seconds): pass
    def close(self): self.out.close()

sys.stdout = sys.stderr
sys.exit(send_pack.main(Pipes))
