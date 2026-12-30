import json, re, subprocess

URL_RE = re.compile(r"https://[a-z0-9-]+\.trycloudflare\.com")

def start_tunnel(port):
    proc = subprocess.Popen(
        ["cloudflared", "tunnel", "--url", f"http://localhost:{port}"],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    for line in proc.stdout:
        match = URL_RE.search(line)
        if match:
            return proc, match.group(0)
    raise RuntimeError(f"Không lấy được URL tunnel cho cổng {port}")

p_web, web_url = start_tunnel(8000)
p_ws, ws_url = start_tunnel(8080)
wss_url = ws_url.replace("https://", "wss://")

config = {
    "web_url": f"{web_url}/test_peer.html",
    "ws_url": wss_url,
}
with open("config.json", "w", encoding="utf-8") as f:
    json.dump(config, f, indent=2)

print("ĐÃ CẬP NHẬT config.json:")
print("  Link gửi mail :", config["web_url"])
print("  Link WebSocket:", config["ws_url"])
print("Giữ cửa sổ này mở khi chạy (Ctrl+C để dừng)...")

try:
    p_web.wait()
except KeyboardInterrupt:
    p_web.terminate()
    p_ws.terminate()