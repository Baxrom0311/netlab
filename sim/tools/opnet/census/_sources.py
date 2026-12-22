"""The reference's model sources and our device index, for the census scripts beside this file."""
import os

ROOT = os.path.expanduser(os.environ.get("NETLAB_OPNET_STD", "~/opnet_std/std"))
INDEX = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "modules", "model",
                     "library", "devices", "index.tsv")


def sources():
    out = []
    for d, _, fs in os.walk(ROOT):
        for f in fs:
            if f.endswith(".ex.c") or f.endswith(".pr.c"):
                out.append("./" + os.path.relpath(os.path.join(d, f), ROOT))
    out.sort()
    assert len(out) == 555, "expected the 555 sources of the 14.5 library, found %d" % len(out)
    return out
