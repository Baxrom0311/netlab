#!/usr/bin/env python3
"""The builder guard as one test: dump what every case builder sets, hold it against the reference.

    run_guard.py <netlab_attr_sweep_tests> [--root DIR] [--keep FILE]

Runs the dump ("[.attr-sweep]", tests/test_attr_sweep.cpp), then `ntm_attr_check.py sweep` over
cases.tsv with classified.tsv, both beside this file. Exit status 0 when no value is SUSPECT, 1
when one is, and 77 (ctest's skip) when the reference's files are not on this machine: the guard
visit's copy of op_models (fetch_nets.sh), the installation's example networks, and its process
models (the defaults and symbols a value is judged by; $NETLAB_OPNET_STD, default ~/opnet_std/std).

PROVENANCE: ours (2027-01-02), after finding W64.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import ntm_attr_check  # noqa: E402

ROOT = os.path.expanduser("~/netlab-oracles/opnet/ema/refroot/guard-sweep-2027-01-02")
EXAMPLES = os.path.expanduser("~/opnet_std/std-full-2026-12-24/example_networks")


def main(argv):
    args = list(argv[1:])
    root, keep = ROOT, None
    if "--root" in args:
        i = args.index("--root"); root = args[i + 1]; del args[i:i + 2]
    if "--keep" in args:
        i = args.index("--keep"); keep = args[i + 1]; del args[i:i + 2]
    if not args:
        print(__doc__)
        return 64
    std = os.path.expanduser(os.environ.get("NETLAB_OPNET_STD", "~/opnet_std/std"))
    for need in (os.path.join(root, "NLMM1-queue.nt.m"), os.path.join(EXAMPLES, "WLAN-11e_study.nt.m"),
                 os.path.join(std, "ip", "ip_dispatch.pr.m")):
        if not os.path.exists(need):
            print(f"skipped: {need} is not on this machine")
            return 77
    with tempfile.TemporaryDirectory() as tmp:
        dump = keep or os.path.join(tmp, "sweep.tsv")
        env = dict(os.environ, NL_ATTR_OUT=dump, TMPDIR=tmp)
        env.pop("NL_ATTR_CASES", None)
        r = subprocess.run([args[0], "[.attr-sweep]"], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           text=True)
        if r.returncode != 0:
            print(r.stdout[-4000:])
            print(f"the dump failed with status {r.returncode}")
            return 1
        return ntm_attr_check.sweep([os.path.join(HERE, "cases.tsv"), dump, os.path.join(HERE, "classified.tsv"),
                                     "--root", root])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
