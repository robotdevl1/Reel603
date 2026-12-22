#!/usr/bin/env python3
"""Where this project's Claude Code tokens went, from the session transcripts.

usage.py [--days N] [--top N]     (default: 7 days, 10 rows)

Prints totals only, never transcript text beyond short command names.
"Units" weigh each kind of token by the API's usual price ratios, input = 1:
cache read 0.1, cache write 1.25 (5 min) or 2 (1 h), output 5. They compare
things with each other; they are not the plan's own meter.
"""
import argparse, collections, glob, json, os, re, time

ap = argparse.ArgumentParser()
ap.add_argument("--days", type=float, default=7)
ap.add_argument("--top", type=int, default=10)
a = ap.parse_args()
root = os.path.expanduser("~/.claude/projects/" + re.sub(r"[^A-Za-z0-9]", "-", os.getcwd()))
IMAGE = 1500  # a rough guess per picture

def size(c):
    """A tool result's tokens, roughly (4 characters each)."""
    if isinstance(c, str):
        return len(c) // 4
    n = 0
    for b in c or []:
        if b.get("type") == "image":
            n += IMAGE
        elif b.get("type") == "text":
            n += len(b["text"]) // 4
    return n

def label(name, inp):
    if name == "Bash":
        cmd = re.sub(r"^\s*(cd \S+\s*(&&|;)\s*)+", "", inp.get("command", ""))
        cmd = re.sub(r"^(\w+=\S*\s+)+", "", cmd)
        w = cmd.split()
        return "Bash: " + (os.path.basename(w[0])[:30] if w else "?")
    if name == "Read":
        p = inp.get("file_path", "")
        return "Read: " + (os.path.basename(p) if p.endswith(".md") else "*" + os.path.splitext(p)[1])
    return name

def scan(path):
    reqs, order, calls, results = {}, [], {}, []
    compactions = 0
    for line in open(path, errors="replace"):
        try:
            d = json.loads(line)
        except ValueError:
            continue
        if d.get("subtype") == "compact_boundary":
            compactions += 1
        m = d.get("message") or {}
        if d.get("type") == "assistant" and m.get("usage"):
            k = d.get("requestId") or m.get("id")
            if k not in reqs:
                order.append(k)
            reqs[k] = (m["usage"], m.get("model", "?"))
            for b in m.get("content") or []:
                if isinstance(b, dict) and b.get("type") == "tool_use":
                    calls[b["id"]] = label(b["name"], b.get("input") or {})
        elif d.get("type") == "user" and isinstance(m.get("content"), list):
            for b in m["content"]:
                if isinstance(b, dict) and b.get("type") == "tool_result":
                    results.append((calls.get(b.get("tool_use_id"), "?"), size(b.get("content")), len(order)))
    kinds, models, ctx = collections.Counter(), collections.Counter(), []
    for k in order:
        u, model = reqs[k]
        w = u.get("cache_creation") or {}
        long = w.get("ephemeral_1h_input_tokens", 0)
        made = u.get("cache_creation_input_tokens", 0) or 0
        read = u.get("cache_read_input_tokens", 0) or 0
        inp = u.get("input_tokens", 0) or 0
        part = {"cache read": read * .1, "cache write": long * 2 + (made - long) * 1.25,
                "input": inp, "output": (u.get("output_tokens", 0) or 0) * 5}
        kinds.update(part)
        models[model] += sum(part.values())
        ctx.append(inp + made + read)
    return dict(path=path, n=len(order), kinds=kinds, models=models, ctx=ctx, results=results,
                compactions=compactions)

since = time.time() - a.days * 86400
main = [scan(p) for p in glob.glob(root + "/*.jsonl") if os.path.getmtime(p) >= since]
main = [s for s in main if s["n"]]
subs = [scan(p) for p in glob.glob(root + "/*/subagents/**/*.jsonl", recursive=True) if os.path.getmtime(p) >= since]
if not main:
    raise SystemExit("no sessions in " + root)
units = lambda s: sum(s["kinds"].values())
tot = sum(map(units, main)); stot = sum(map(units, subs)); everything = tot + stot
print(f"{len(main)} sessions active in {a.days:g} days; {everything/1e6:.1f}M units, subagents {100*stot/everything:.0f}%")
k = sum((s["kinds"] for s in main + subs), collections.Counter())
print("by kind:  " + ", ".join(f"{n} {100*v/everything:.0f}%" for n, v in k.most_common()))
k = sum((s["models"] for s in main + subs), collections.Counter())
print("by model: " + ", ".join(f"{n} {100*v/everything:.0f}%" for n, v in k.most_common()))
med = lambda x: sorted(x)[len(x) // 2]
print(f"median session: {med([s['n'] for s in main])} requests, first context {med([s['ctx'][0] for s in main])/1e3:.0f}k, "
      f"peak {med([max(s['ctx']) for s in main])/1e3:.0f}k; compactions {sum(s['compactions'] for s in main)}")
bands = collections.Counter()
for s in main:
    for c in s["ctx"]:
        bands[min(c // 100000, 5)] += c
print("context re-read, by its size then: " + ", ".join(
    f"{b*100}k+ {100*v/sum(bands.values()):.0f}%" for b, v in sorted(bands.items())))
print(f"\n{'session':10}{'share':>6}{'reqs':>6}{'avg ctx':>9}{'peak':>7}")
for s in sorted(main, key=units, reverse=True)[:a.top]:
    print(f"{os.path.basename(s['path'])[:8]:10}{100*units(s)/everything:5.0f}%{s['n']:6}"
          f"{sum(s['ctx'])/s['n']/1e3:8.0f}k{max(s['ctx'])/1e3:6.0f}k")
size_, carry, count = collections.Counter(), collections.Counter(), collections.Counter()
for s in main:
    for name, t, at in s["results"]:
        size_[name] += t; count[name] += 1; carry[name] += t * (s["n"] - at)
allc = sum(carry.values()) or 1
print("\ntool results (tokens ~chars/4; 'carried' = size x requests after it, ignoring compaction)")
print(f"{'tool':34}{'calls':>6}{'tokens':>9}{'each':>7}{'carried':>9}")
for name, v in carry.most_common(a.top):
    print(f"{name:34}{count[name]:6}{size_[name]/1e3:8.0f}k{size_[name]//count[name]:7}{100*v/allc:8.0f}%")
