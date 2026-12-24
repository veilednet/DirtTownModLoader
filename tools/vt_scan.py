"""Has VirusTotal scan the finished release files (.github/workflows/release.yml, job "virustotal").

    python tools/vt_scan.py REPORT.json FILE...

Needs the API key in the environment as VT_API_KEY. Without one it says so and checks nothing. Fails when a scan did not
finish, or when a file is flagged by more than MAX_SMALL engines or by any engine that is not in SMALL. Every flag is
shown, also the ones that do not stop the release. Only the files named here are sent, the ones players download anyway.
"""
import hashlib, json, os, sys, time, urllib.error, urllib.request, uuid
from pathlib import Path

API = "https://www.virustotal.com/api/v3"
PAUSE = 16                                               # the free key allows 4 requests a minute
SMALL = {"Bkav", "Cynet", "Jiangmin", "MaxSecure", "SecureAge", "Zillya"}   # few users, many false alarms
MAX_SMALL = 2
MIN_ENGINES = 40                                         # fewer answers than this is not a finished scan


def call(path, body=None, kind=None):
    head = {"x-apikey": os.environ["VT_API_KEY"], "accept": "application/json"}
    if kind:
        head["content-type"] = kind
    for tries in range(5):
        time.sleep(PAUSE)
        try:
            with urllib.request.urlopen(urllib.request.Request(API + path, body, head), timeout=120) as reply:
                return json.load(reply)["data"]
        except urllib.error.HTTPError as err:
            if err.code not in (429, 500, 502, 503, 504) or tries == 4:
                raise SystemExit(f"VirusTotal answered {err.code} for {path.split('/')[1]}")


def scan(file):
    data, mark = file.read_bytes(), uuid.uuid4().hex
    body = (f'--{mark}\r\nContent-Disposition: form-data; name="file"; filename="{file.name}"\r\n'
            "Content-Type: application/octet-stream\r\n\r\n").encode() + data + f"\r\n--{mark}--\r\n".encode()
    job = call("/files", body, "multipart/form-data; boundary=" + mark)["id"]
    sha, result = hashlib.sha256(data).hexdigest(), {}
    for _ in range(40):
        result = call("/analyses/" + job)["attributes"]
        if result["status"] == "completed":
            break
    seen = result.get("results", {})
    flagged = {n: r.get("result") or r["category"] for n, r in seen.items() if r["category"] in ("malicious", "suspicious")}
    clean = sum(r["category"] in ("undetected", "harmless") for r in seen.values())
    done = result.get("status") == "completed" and clean + len(flagged) >= MIN_ENGINES
    return {"file": file.name, "sha256": sha, "done": done, "clean": clean, "flagged": flagged,
            "stops": not done or len(flagged) > MAX_SMALL or not set(flagged) <= SMALL,
            "link": "https://www.virustotal.com/gui/file/" + sha}


def main():
    report, files = Path(sys.argv[1]), [Path(f) for f in sys.argv[2:]]
    if not files or not all(f.is_file() for f in files):
        sys.exit("no such file: " + ", ".join(map(str, files)))
    if not os.environ.get("VT_API_KEY"):
        report.write_text(json.dumps({"scanned": False, "files": []}))
        return print("::warning::NOT SCANNED: this repo has no VT_API_KEY secret")
    rows = [scan(f) for f in files]
    report.write_text(json.dumps({"scanned": True, "files": rows}, indent=1))
    lines = [f"{r['file']}: {len(r['flagged'])} flagged, {r['clean']} clean{'' if r['done'] else ', NOT FINISHED'}{', STOPS THE RELEASE' if r['stops'] else ''} "
             f"{r['flagged'] or ''} {r['link']}" for r in rows]
    print("\n".join(lines))
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as out:
            out.write("## VirusTotal\n\n" + "\n".join("- " + line for line in lines) + "\n")
    if any(r["stops"] for r in rows):
        sys.exit(1)


if __name__ == "__main__":
    main()
