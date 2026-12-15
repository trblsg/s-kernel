"""Execute actual read-only provider audit from mkjobs.py on a synthetic image."""
import contextlib
import io
import os
from pathlib import Path
import plistlib
import tempfile

source = (Path(__file__).resolve().parents[2] / "userland/mkjobs.py").read_text(encoding="utf-8")
code = source[source.index("def p1585_provider_audit():"):]
with tempfile.TemporaryDirectory() as root:
    src, angels, dest = [Path(root) / d for d in ("daemons", "angels", "generated")]
    for d in (src, angels, dest):
        d.mkdir()
    def job(d, label, service):
        (d / (label + ".plist")).write_bytes(plistlib.dumps({"Label": label, "Program": "/usr/libexec/test", "MachServices": {service: True}, "KeepAlive": True}))
    job(src, "com.apple.dmd", "com.apple.dmd.policy")
    job(angels, "com.apple.wifid", "com.apple.wifi.manager")
    job(dest, "com.apple.wifid", "com.apple.wifi.manager")
    job(src, "com.apple.searchpartyd", "com.apple.icloud.searchpartyd.ownersession")
    job(dest, "search-alternate", "com.apple.icloud.searchpartyd.ownersession")
    job(src, "com.apple.syncdefaultsd", "com.apple.kvsd")
    job(dest, "different-label", "com.apple.kvsd")
    job(src, "com.apple.usermanagerd", "com.apple.system.libinfo.muser")
    job(dest, "com.apple.usermanagerd", "com.apple.system.libinfo.muser")
    (src / "broken.plist").write_bytes(b"not a plist")
    before = {p: p.read_bytes() for d in (src, angels, dest) for p in d.iterdir()}
    env = dict(os=os, plistlib=plistlib, src=str(src), angels=str(angels), dest=str(dest), DENY=("wifi", "com.apple.dmd"), labels=[], rest=True, present=lambda p: p == "/usr/libexec/test")
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        exec(code, env)
    result = out.getvalue()
    assert "service=com.apple.dmd.policy plist=com.apple.dmd.plist" in result
    assert "deny=com.apple.dmd generated=0" in result
    assert "deny=wifi generated=1" in result
    assert "providers=1 malformed=1" in result
    assert "service=com.apple.kvsd declarations=1 enabled_decl=1 malformed=0" in result
    assert "service=com.apple.dmd.policy declarations=0 enabled_decl=0" in result
    assert "service=com.apple.icloud.searchpartyd.ownersession declarations=1 enabled_decl=1 malformed=0" in result
    assert "service=com.apple.routined.registration declarations=0 enabled_decl=0 malformed=0" in result
    assert "service=com.apple.system.libinfo.muser declarations=1 enabled_decl=1 malformed=0" in result
    assert before == {p: p.read_bytes() for d in (src, angels, dest) for p in d.iterdir()}
print("PASS P1585 read-only exact provider audit")
