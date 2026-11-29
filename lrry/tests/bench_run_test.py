#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 OSCILL/R (L/RRY). Part of L/RRY, a modified version of Felucca.
"""Host test of tools/bench_run.py (bench suite stage 1): the suite parser and the runner against the Mac twin
(build/host/bench_sim --serve): a whole short run, the result files, a name that does not match, and a unit that restarts mid-test."""
import csv
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import bench_run as br  # noqa: E402

SIM = os.environ.get("BENCH_SIM_BIN") or os.path.join(ROOT, "build", "host", "bench_sim")   # (BENCH_SIM_BIN: a twin built elsewhere)
bad = 0


def check(name, ok):
    global bad
    print(f"bench_run: {name:<110} {'ok' if ok else 'FAIL'}")
    bad += not ok


# ---- the parser
check("note names: C4 = 60, A0 = 21, Eb2 = 39, F#4 = 66, 72", [br.note_of(x) for x in ("C4", "A0", "Eb2", "F#4", "72")] == [60, 21, 39, 66, 72])
try:
    br.parse_suite("test A x\nat 0 frobnicate C4\n")
    check("a wrong word in a suite is an error with its line", False)
except br.SuiteError as e:
    check("a wrong word in a suite is an error with its line", "line 2" in str(e))

# ---- the runner against the Mac twin
if not os.path.exists(SIM):
    print("bench_run: build/host/bench_sim not built: the runner is not run against it")
    sys.exit(1 if bad else 0)
quick = os.path.join(ROOT, "tests", "bench_quick.txt")
with tempfile.TemporaryDirectory() as tmp:
    out = os.path.join(tmp, "run")
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "bench_run.py"), "--sim", SIM, "--suite", quick, "--out", out, "--runs", tmp], capture_output=True, text=True)
    summ = open(os.path.join(out, "summary.txt")).read() if os.path.exists(os.path.join(out, "summary.txt")) else ""
    rows = list(csv.DictReader(open(os.path.join(out, "results.csv")))) if os.path.exists(os.path.join(out, "results.csv")) else []
    by = {x["test"]: x for x in rows}
    check("a whole run against the twin: the files (results.csv, summary.txt, unit.txt, console.log, suite.txt, soak_checks.csv)",
          all(os.path.exists(os.path.join(out, f)) for f in ("results.csv", "summary.txt", "unit.txt", "console.log", "suite.txt", "soak_checks.csv")))
    check("..7 tests, 6 PASS, the wrong name SKIPPED with the reason, exit code 0", len(rows) == 7 and by["WRONG-NAME"]["verdict"] == "SKIP" and "expects" in by["WRONG-NAME"]["why"]
          and sum(x["verdict"] == "PASS" for x in rows) == 6 and r.returncode == 0)
    check("..the CPU window: PATCH-61 measured 2.5 s = 862 halves; the flash test wrote once; the matrix test ran",
          by["PATCH-61"]["halves"] == "862" and by["FLASH-WRITE"]["flashes"] == "1" and by["MATRIX-SH"]["verdict"] == "PASS" and by["RUN-LEGATO"]["verdict"] == "PASS")
    sk = list(csv.DictReader(open(os.path.join(out, "soak_checks.csv"))))
    check("..the soak: the RAM check and the counters read every 5 s (3 times in 20 s)", len(sk) >= 3 and all(x["ramcode"] in ("-", "OK") for x in sk))
    check("..the log has the BT lines and the echo of the words", "BT,SOAK-SHORT,DONE" in open(os.path.join(out, "console.log")).read() and "## bench reset" in open(os.path.join(out, "console.log")).read())
    check("..the summary lists every test with CPU, voices, NOTES, verdict", all(n in summ for n in ("SILENCE", "PATCH-61", "WRONG-NAME", "SOAK-SHORT")) and "6 PASS  0 WARN  0 FAIL  1 SKIP" in summ)

    out2 = os.path.join(tmp, "crash")
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "bench_run.py"), "--sim", SIM, "--suite", quick, "--out", out2, "--runs", tmp, "--sim-crash-in", "FLASH-WRITE"], capture_output=True, text=True)
    rows = list(csv.DictReader(open(os.path.join(out2, "results.csv"))))
    by = {x["test"]: x for x in rows}
    check("a unit that restarts during a test: that test FAILs (CRASH with the record), the run goes on and the later tests PASS, exit code 1",
          by["FLASH-WRITE"]["verdict"] == "FAIL" and "CRASH" in by["FLASH-WRITE"]["why"] and by["MATRIX-SH"]["verdict"] == "PASS" and by["SOAK-SHORT"]["verdict"] == "PASS" and r.returncode == 1)
    # ---- core 1 (the two-core build's columns): the twin plays scenarios (BENCH_SIM_TC), the runner's rules for them (BENCH_TWOCORE1.md)
    def tc_run(scn, *extra):
        o = os.path.join(tmp, "tc_" + scn + "_" + str(len(extra)))
        env = dict(os.environ, BENCH_SIM_TC=scn)
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "bench_run.py"), "--sim", SIM, "--suite", quick, "--only", "SILENCE,PATCH-61",
                            "--out", o, "--runs", tmp, *extra], capture_output=True, text=True, env=env)
        rows = list(csv.DictReader(open(os.path.join(o, "results.csv")))) if os.path.exists(os.path.join(o, "results.csv")) else []
        sm = open(os.path.join(o, "summary.txt")).read() if os.path.exists(os.path.join(o, "summary.txt")) else ""
        return r, {x["test"]: x for x in rows}, sm

    r, by, sm = tc_run("ok")
    check("core 1 ok: the summary starts 'two cores active', results.csv carries tc=2 and the counters (blocks, in time), PASS, exit 0",
          sm.startswith("CORES: two cores active") and by["PATCH-61"]["tc"] == "2" and by["PATCH-61"]["tcwhy"] == "OK" and int(by["PATCH-61"]["tcblocks"]) > 100
          and by["PATCH-61"]["tcblocks"] == by["PATCH-61"]["tcintime"] and by["PATCH-61"]["c1stack"] == "1208" and by["PATCH-61"]["verdict"] == "PASS" and r.returncode == 0)
    check("..the counters are per test (SILENCE's blocks are not in PATCH-61's) and the summary has the core 1 column '2c ok'",
          0 < int(by["SILENCE"]["tcblocks"]) < 4 * 700 and "2c ok" in sm)
    r, by, sm = tc_run("late")
    check("late blocks: WARN with the count, exit 0", by["PATCH-61"]["verdict"] == "WARN" and re.search(r"\d+ late blocks", by["PATCH-61"]["why"]) and r.returncode == 0
          and int(by["PATCH-61"]["tclate"]) > 0 and by["PATCH-61"]["c1late"] == by["PATCH-61"]["tclate"] and "2c L" in sm)
    r, by, sm = tc_run("vlate")
    check("very late blocks that finished in their half and paused nothing (BENCHT3): WARN with the count, exit 0",
          by["PATCH-61"]["verdict"] == "WARN" and re.search(r"\d+ very late blocks \(the job finished inside its wait limit; nothing paused\)", by["PATCH-61"]["why"]) and r.returncode == 0
          and by["PATCH-61"]["c1over"] == by["PATCH-61"]["tcvlate"] == by["PATCH-61"]["tcvlok"] and by["PATCH-61"]["tcpauses"] == "0")
    r, by, sm = tc_run("vlaterun")
    check("a very late block that paused the jobs (BENCHT3: by a run): FAIL naming the pause and its reason, exit 1",
          by["PATCH-61"]["verdict"] == "FAIL" and re.search(r"\d+ pauses \(fault 0, run of very late \d+, window 0, run of late 0\)", by["PATCH-61"]["why"]) and r.returncode == 1 and int(by["PATCH-61"]["tcprun"]) == int(by["PATCH-61"]["tcpauses"]) > 0)
    r, by, sm = tc_run("silent")
    check("silent blocks: FAIL (with the silent count in the reason); the pause they cause is counted as a fault", by["PATCH-61"]["verdict"] == "FAIL" and "silent blocks" in by["PATCH-61"]["why"] and r.returncode == 1
          and int(by["PATCH-61"]["tcpfault"]) == int(by["PATCH-61"]["tcpauses"]) > 0)
    r, by, sm = tc_run("floor")
    check("own blocks because of the floor (BENCHT3): not a fault (PASS), named in the info and in the own split, which still adds up to own",
          by["PATCH-61"]["verdict"] == "PASS" and "floor (core 1's measured run time" in by["PATCH-61"]["info"] and int(by["PATCH-61"]["tmownfl"]) == int(by["PATCH-61"]["tcown"]) > 0 and r.returncode == 0)
    r, by, sm = tc_run("own")
    check("own blocks (core 0 rendered every voice itself): PASS, reported as info only",
          by["PATCH-61"]["verdict"] == "PASS" and "[info: own " in sm and by["PATCH-61"]["info"].startswith("own ") and r.returncode == 0)
    for scn, word in (("noanswer", "NOANSWER"), ("notarmed", "NOTARMED"), ("prev", "PREV-HANG")):
        r, by, sm = tc_run(scn)
        check(f"one core ({scn}): the summary's first line says 'one core, reason {word}', results.csv tc=1 and the same reason, PASS (own is info), exit 0",
              sm.startswith(f"CORES: one core, reason {word}") and by["PATCH-61"]["tc"] == "1" and by["PATCH-61"]["tcwhy"] == word and by["PATCH-61"]["verdict"] == "PASS"
              and "1c" in sm and r.returncode == 0)
    r, by, sm = tc_run("failhang")
    check("core 1 stopped in the middle of the session (HANG): FAIL, the reason named", by["SILENCE"]["verdict"] == "FAIL" and "core 1 stopped" in by["SILENCE"]["why"]
          and "FAIL-HANG" in by["SILENCE"]["why"] and r.returncode == 1)
    r, by, sm = tc_run("noanswer", "--two-core")
    check("--two-core on a one-core session: stops before any test, says why and that the Mac cannot restart the unit, exit non-zero",
          r.returncode != 0 and "NOANSWER" in (r.stderr + r.stdout) and "Nothing was run" in (r.stderr + r.stdout) and not by)
    r, by, sm = tc_run("ok", "--two-core")
    check("--two-core on a two-core session runs as usual", r.returncode == 0 and by["PATCH-61"]["verdict"] == "PASS")

    # ---- the serial path: a pseudo-terminal with the twin behind it, speaking as the unit's console does (the typed characters echoed, a reply after CR LF, the
    # prompt "> ", the result line arriving by itself), 10 times faster than real time
    import os as _os
    import select as _select
    import threading
    import time as _time
    master, slave = _os.openpty()
    import tty
    tty.setraw(slave)                                    # (no echo, no line editing: the unit's USB serial does none)
    pty_name = _os.ttyname(slave)
    stop = threading.Event()
    sim = subprocess.Popen([SIM, "--serve"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)

    def talk(line):
        sim.stdin.write(line + "\n")
        sim.stdin.flush()
        out = []
        while True:
            ln = sim.stdout.readline()
            if ln.rstrip("\r\n") == "@done":
                return out
            out.append(ln.rstrip("\r\n"))

    def console():
        buf = b""
        _os.write(master, b"\r\nLRRY console - 'help'\r\n> ")
        last = _time.monotonic()
        while not stop.is_set():
            r, _, _ = _select.select([master], [], [], 0.01)
            if r:
                d = _os.read(master, 256)
                for c in d:
                    if c in (13, 10):
                        if c == 10 and not buf:
                            continue
                        _os.write(master, b"\r\n")
                        for ln in talk(buf.decode()):
                            _os.write(master, (ln + "\r\n").encode())
                        _os.write(master, b"> ")
                        buf = b""
                    else:
                        buf += bytes([c])
                        _os.write(master, bytes([c]))
            now = _time.monotonic()
            if now - last >= 0.02:
                last = now
                for ln in talk("@adv 200"):                     # (200 ms of the twin's time every 20 ms: 10 times real time)
                    _os.write(master, (ln + "\r\n").encode())
                    _os.write(master, b"> ")
    th = threading.Thread(target=console, daemon=True)
    th.start()
    out3 = os.path.join(tmp, "serial")
    t0 = _time.monotonic()
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "bench_run.py"), "--port", pty_name, "--suite", quick, "--out", out3, "--runs", tmp, "--only", "SILENCE,PATCH-61,FLASH-WRITE,SOAK-SHORT", "--no-caffeinate"],
                       capture_output=True, text=True, timeout=120)
    stop.set()
    th.join(2)
    sim.stdin.close()
    sim.wait()
    rows = list(csv.DictReader(open(os.path.join(out3, "results.csv")))) if os.path.exists(os.path.join(out3, "results.csv")) else []
    check("the serial path (a pseudo-terminal speaking as the console does): 4 tests, all PASS, the result lines found among the echo and the prompts",
          len(rows) == 4 and all(x["verdict"] == "PASS" for x in rows) and r.returncode == 0 and rows[1]["halves"] == "862")
    if r.returncode or len(rows) != 4:
        print(r.stdout[-1500:], r.stderr[-800:])
# ---- BENCHR2: `repeat N`, the lead-in of a recorded timeline
rn, rt = br.parse_suite("test A x\nrepeat 3\nat 0 chord C4 vel 90\ntail 1\ntest B y\nat 0 note C4 len 1\n")
check("the suite word `repeat N` sets the test's repeat count (A 3, B 1)", [t.repeat for t in rt] == [3, 1])
bad_repeat = []
for txt in ("test A x\nrepeat 0\n", "test A x\nrepeat 51\n", "test A x\nrepeat\n", "repeat 2\n"):
    try:
        br.parse_suite(txt)
        bad_repeat.append(txt)
    except br.SuiteError:
        pass
check("`repeat 0`, `repeat 51`, `repeat` without a number and `repeat` outside a test are refused", not bad_repeat)
e0, d0 = br.expand(rt[0])
e1, d1 = br.expand(rt[0], None, 600)
check("expand with a lead-in of 600 ms: every event 600 ms later (the T inside the word too), the length 600 ms longer; with no lead-in as before",
      [t + 600 for t, _ in e0] == [t for t, _ in e1] and d1 == d0 + 600 and all(w1.startswith(f"ev {t1} ") for t1, w1 in e1) and br.expand(rt[0], None, 0) == (e0, d0))
try:
    br.RecCfg(lead=0.4, mark_after=0.35).check()
    lead_ok = False
except br.SuiteError:
    lead_ok = True
check("the recording settings: a lead-in that is not 0.1 s longer than the mark's delay is refused (the mark must fall before the first note); the defaults are 1.0 / 0.6 / 0.35 / 0 / 60 ms",
      lead_ok and (br.RecCfg().settle, br.RecCfg().lead, br.RecCfg().mark_after, br.RecCfg().under_limit, br.RecCfg().match_s) == (1.0, 0.6, 0.35, 0, 0.06) and br.RecCfg().setup_wait is None)
# the USB underrun rule: judged from the mark, with a threshold
row = {"status": "DONE", "miss": "0", "peak": "50", "ramcode": "OK", "lost": "0", "boots": "1", "uac_under": "13", "uac_over": "0", "uac_missed": "0", "uac_stalls": "0", "uac_hz": "44100", "tc": "-"}
tst = br.Test("STRESS-X", "")
v_old, w_old = br.verdict(row, {"boots": 1, "uac_under": 0, "uac_over": 0, "uac_missed": 0, "uac_stalls": 0}, tst)
v_a, w_a = br.verdict(row, {"boots": 1, "uac_under": 13, "uac_over": 0, "uac_missed": 0, "uac_stalls": 0, "marked": True, "under_limit": 0}, tst)
v_b, w_b = br.verdict(row, {"boots": 1, "uac_under": 12, "uac_over": 0, "uac_missed": 0, "uac_stalls": 0, "marked": True, "under_limit": 0}, tst)
v_c, w_c = br.verdict(row, {"boots": 1, "uac_under": 11, "uac_over": 0, "uac_missed": 0, "uac_stalls": 0, "marked": True, "under_limit": 2}, tst)
v_d, w_d = br.verdict(row, {"boots": 1, "uac_under": 10, "uac_over": 0, "uac_missed": 0, "uac_stalls": 0, "marked": True, "under_limit": 2}, tst)
check("underruns: +13 since the session start FAILs an unmarked run as before; 0 after the mark PASSes; +1 after the mark FAILs ('after the mark'); with the limit 2: +2 PASS, +3 FAIL",
      v_old == "FAIL" and "under +13" in w_old and "after the mark" not in w_old and v_a == "PASS" and v_b == "FAIL" and "under +1 after the mark" in w_b and v_c == "PASS" and v_d == "FAIL" and "(limit 2)" in w_d)
print("bench_run: " + ("FAIL" if bad else "all checks passed"))
sys.exit(1 if bad else 0)
