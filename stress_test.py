"""
chatroom 压测脚本
用法：python stress_test.py [并发数] [每客户端发送消息数]
示例：python stress_test.py 20 10

前提：
  1. 服务端已启动（监听 127.0.0.1:5555，TLS）
  2. Python >= 3.8

注意：本脚本跳过服务端证书验证（ssl.CERT_NONE），仅用于本地压测。
      压测前自动向数据库写入专用测试账户，结束后自动清理。
"""

import ssl
import socket
import sqlite3
import threading
import time
import hashlib
import sys
import statistics

# ── 配置 ──────────────────────────────────────────────
HOST        = "127.0.0.1"
PORT        = 5555
CONCURRENCY = int(sys.argv[1]) if len(sys.argv) > 1 else 20   # 并发客户端数
MSG_COUNT   = int(sys.argv[2]) if len(sys.argv) > 2 else 10   # 每客户端发送消息数

# 服务端 SQLite 数据库路径（与服务端可执行文件同目录）
DB_PATH = r"D:\chatroom\socketsever\build\Desktop_Qt_6_10_2_MinGW_64_bit-Debug\debug\chatroom.db"

# 压测专用账户前缀，避免与业务账户冲突
STRESS_PREFIX  = "stress_"
STRESS_PASS    = "stress_pass"

# ── 工具函数 ──────────────────────────────────────────
def sha256hex(s: str) -> str:
    return hashlib.sha256(s.encode()).hexdigest()

def make_ssl_context() -> ssl.SSLContext:
    """跳过证书验证，仅用于本地压测"""
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    ctx.check_hostname = False
    ctx.verify_mode    = ssl.CERT_NONE
    return ctx

# ── 数据库：压测账户的创建与清理 ──────────────────────
def setup_stress_accounts(n: int):
    """向 chatroom.db 插入 n 个压测专用账户（已存在则跳过）"""
    conn = sqlite3.connect(DB_PATH)
    cur  = conn.cursor()
    for i in range(n):
        username = f"{STRESS_PREFIX}{i}"
        pwd_hash = sha256hex(STRESS_PASS)
        # INSERT OR IGNORE：已存在则跳过，不影响现有数据
        cur.execute(
            "INSERT OR IGNORE INTO users (username, password_hash) VALUES (?, ?)",
            (username, pwd_hash)
        )
    conn.commit()
    conn.close()
    print(f"[DB] 已准备 {n} 个压测账户（{STRESS_PREFIX}0 ~ {STRESS_PREFIX}{n-1}）")

def cleanup_stress_accounts(n: int):
    """测试结束后删除压测专用账户"""
    conn = sqlite3.connect(DB_PATH)
    cur  = conn.cursor()
    cur.execute(
        f"DELETE FROM users WHERE username LIKE '{STRESS_PREFIX}%'"
    )
    deleted = cur.rowcount
    conn.commit()
    conn.close()
    print(f"[DB] 已清理 {deleted} 个压测账户")

# ── 单客户端逻辑 ──────────────────────────────────────
def run_client(client_id: int, results: dict):
    # 每个客户端使用独立的压测账户，不会触发"重复登录"拦截
    username = f"{STRESS_PREFIX}{client_id}"
    password = STRESS_PASS

    latencies   = []   # 每条消息的往返延迟（ms）
    errors      = []
    connected   = False

    try:
        ctx  = make_ssl_context()
        raw  = socket.create_connection((HOST, PORT), timeout=5)
        conn = ctx.wrap_socket(raw, server_hostname=HOST)
        connected = True

        recv_buf = b""

        def recv_line(timeout=3.0) -> str:
            """阻塞读取一行（以 \\n 结尾），超时返回空串"""
            nonlocal recv_buf
            deadline = time.time() + timeout
            while True:
                if b"\n" in recv_buf:
                    idx      = recv_buf.index(b"\n")
                    line     = recv_buf[:idx].decode(errors="replace").strip()
                    recv_buf = recv_buf[idx + 1:]
                    return line
                remaining = deadline - time.time()
                if remaining <= 0:
                    return ""
                conn.settimeout(remaining)
                chunk = conn.recv(4096)
                if not chunk:
                    return ""
                recv_buf += chunk

        # 登录（用原始账户名，服务端验证哈希）
        login_msg = f"LOGIN:{username}:{sha256hex(password)}\n"
        conn.sendall(login_msg.encode())

        # 服务端连接后会先推送 SYSTEM 欢迎消息，需跳过，等到 LOGIN_OK/FAIL
        resp = ""
        deadline = time.time() + 5
        while time.time() < deadline:
            line = recv_line(timeout=max(0.1, deadline - time.time()))
            if line.startswith("LOGIN_OK") or line.startswith("LOGIN_FAIL"):
                resp = line
                break
            # SYSTEM: 或其他非登录响应，继续等待

        if not resp.startswith("LOGIN_OK"):
            errors.append(f"登录失败: {resp}")
            conn.close()
            results[client_id] = {"connected": True, "login_ok": False,
                                   "latencies": [], "errors": errors}
            return

        # 发送消息并测量往返延迟
        for i in range(MSG_COUNT):
            msg  = f"压测消息 client={client_id} seq={i}"
            t0   = time.perf_counter()
            conn.sendall((msg + "\n").encode())

            # 等待服务端广播回来（含自己发的那条）
            echo = recv_line(timeout=3)
            t1   = time.perf_counter()

            if echo:
                latencies.append((t1 - t0) * 1000)   # 转换为 ms
            else:
                errors.append(f"seq={i} 未收到回显")

            time.sleep(0.05)   # 50ms 间隔，避免瞬间洪泛

        conn.close()

    except Exception as e:
        errors.append(str(e))

    results[client_id] = {
        "connected":  connected,
        "login_ok":   True,
        "latencies":  latencies,
        "errors":     errors,
    }

# ── 主流程 ────────────────────────────────────────────
def main():
    print(f"压测开始：{CONCURRENCY} 个并发客户端，每客户端发 {MSG_COUNT} 条消息")
    print(f"目标：{HOST}:{PORT}\n")

    # 压测前写入专用账户
    setup_stress_accounts(CONCURRENCY)

    results  = {}
    threads  = []
    t_start  = time.time()

    for i in range(CONCURRENCY):
        t = threading.Thread(target=run_client, args=(i, results), daemon=True)
        threads.append(t)

    # 分批启动，每批 BATCH_SIZE 个，批间隔 BATCH_INTERVAL 秒
    # 避免瞬间冲击导致服务端 backlog 溢出
    BATCH_SIZE     = 20
    BATCH_INTERVAL = 0.5   # 秒

    for i, t in enumerate(threads):
        t.start()
        if (i + 1) % BATCH_SIZE == 0:
            print(f"  已启动 {i + 1} / {CONCURRENCY} 个客户端...")
            time.sleep(BATCH_INTERVAL)

    for t in threads:
        t.join(timeout=60)

    elapsed = time.time() - t_start

    # ── 汇总统计 ──────────────────────────────────────
    total_connected = sum(1 for r in results.values() if r.get("connected"))
    total_login_ok  = sum(1 for r in results.values() if r.get("login_ok"))
    all_latencies   = [l for r in results.values() for l in r.get("latencies", [])]
    all_errors      = [e for r in results.values() for e in r.get("errors", [])]

    print("=" * 50)
    print(f"总耗时          : {elapsed:.2f} s")
    print(f"成功连接        : {total_connected} / {CONCURRENCY}")
    print(f"成功登录        : {total_login_ok}  / {CONCURRENCY}")
    print(f"消息总数        : {len(all_latencies)} / {CONCURRENCY * MSG_COUNT}")

    if all_latencies:
        print(f"往返延迟 avg    : {statistics.mean(all_latencies):.2f} ms")
        print(f"往返延迟 median : {statistics.median(all_latencies):.2f} ms")
        print(f"往返延迟 max    : {max(all_latencies):.2f} ms")
        print(f"往返延迟 min    : {min(all_latencies):.2f} ms")

    if all_errors:
        print(f"\n错误 ({len(all_errors)} 条):")
        for e in all_errors[:10]:   # 最多显示 10 条
            print(f"  - {e}")
    else:
        print("\n无错误")
    print("=" * 50)

    # 压测结束后清理专用账户
    cleanup_stress_accounts(CONCURRENCY)

if __name__ == "__main__":
    main()
