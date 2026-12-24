# -*- coding: utf-8 -*-
import asyncio
import base64
import hashlib
import json
import mimetypes
import os
import re
import sqlite3
import threading
import uuid
from contextlib import contextmanager
from pathlib import Path
from urllib.parse import parse_qs, urlparse

try:
    import pymysql
except ImportError:  # SQLite 模式不强制依赖 pymysql
    pymysql = None

import websockets
from flask import Flask, g, jsonify, request, send_file
from werkzeug.security import check_password_hash, generate_password_hash
from websockets.exceptions import ConnectionClosed


BASE_DIR = Path(__file__).resolve().parent
CONFIG_PATH = BASE_DIR / "config.json"
UPLOAD_DIR = BASE_DIR / "uploads"

SCHEMA_STATEMENTS = [
    """
    CREATE TABLE IF NOT EXISTS users (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        username VARCHAR(50) NOT NULL UNIQUE,
        email VARCHAR(100) NOT NULL UNIQUE,
        pwd_hash VARCHAR(255) NOT NULL,
        nickname VARCHAR(50) NOT NULL DEFAULT '',
        avatar VARCHAR(255) NOT NULL DEFAULT '',
        signature VARCHAR(255) NOT NULL DEFAULT '',
        status TINYINT NOT NULL DEFAULT 0,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS friends (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        user_id BIGINT UNSIGNED NOT NULL,
        friend_id BIGINT UNSIGNED NOT NULL,
        remark VARCHAR(50) NOT NULL DEFAULT '',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        UNIQUE KEY uniq_friendship (user_id, friend_id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS friend_requests (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        requester_id BIGINT UNSIGNED NOT NULL,
        receiver_id BIGINT UNSIGNED NOT NULL,
        message VARCHAR(255) NOT NULL DEFAULT '',
        status ENUM('pending', 'accepted', 'rejected') NOT NULL DEFAULT 'pending',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        handled_at TIMESTAMP NULL DEFAULT NULL
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS conversations (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        type ENUM('private', 'group') NOT NULL DEFAULT 'private',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS conversation_members (
        conversation_id BIGINT UNSIGNED NOT NULL,
        user_id BIGINT UNSIGNED NOT NULL,
        PRIMARY KEY (conversation_id, user_id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS messages (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        conversation_id BIGINT UNSIGNED NOT NULL,
        sender_id BIGINT UNSIGNED NOT NULL,
        content LONGTEXT NOT NULL,
        msg_type TINYINT NOT NULL DEFAULT 0,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS attachments (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        owner_id BIGINT UNSIGNED NOT NULL,
        stored_name VARCHAR(255) NOT NULL,
        original_name VARCHAR(255) NOT NULL,
        mime_type VARCHAR(120) NOT NULL DEFAULT '',
        kind VARCHAR(24) NOT NULL DEFAULT 'file',
        size BIGINT UNSIGNED NOT NULL DEFAULT 0,
        sha256 VARCHAR(64) NOT NULL DEFAULT '',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moments (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        user_id BIGINT UNSIGNED NOT NULL,
        content TEXT NOT NULL,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        INDEX idx_moments_user (user_id, id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moment_images (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        moment_id BIGINT UNSIGNED NOT NULL,
        attachment_id BIGINT UNSIGNED NOT NULL,
        sort_order INT NOT NULL DEFAULT 0
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moment_likes (
        moment_id BIGINT UNSIGNED NOT NULL,
        user_id BIGINT UNSIGNED NOT NULL,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        PRIMARY KEY (moment_id, user_id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moment_comments (
        id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
        moment_id BIGINT UNSIGNED NOT NULL,
        user_id BIGINT UNSIGNED NOT NULL,
        content VARCHAR(500) NOT NULL,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
]

SCHEMA_STATEMENTS_SQLITE = [
    """
    CREATE TABLE IF NOT EXISTS users (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        username TEXT NOT NULL UNIQUE,
        email TEXT NOT NULL UNIQUE,
        pwd_hash TEXT NOT NULL,
        nickname TEXT NOT NULL DEFAULT '',
        avatar TEXT NOT NULL DEFAULT '',
        signature TEXT NOT NULL DEFAULT '',
        status INTEGER NOT NULL DEFAULT 0,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS friends (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        user_id INTEGER NOT NULL,
        friend_id INTEGER NOT NULL,
        remark TEXT NOT NULL DEFAULT '',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        UNIQUE(user_id, friend_id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS friend_requests (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        requester_id INTEGER NOT NULL,
        receiver_id INTEGER NOT NULL,
        message TEXT NOT NULL DEFAULT '',
        status TEXT NOT NULL DEFAULT 'pending',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        handled_at TIMESTAMP NULL DEFAULT NULL
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS conversations (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        type TEXT NOT NULL DEFAULT 'private',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS conversation_members (
        conversation_id INTEGER NOT NULL,
        user_id INTEGER NOT NULL,
        last_cleared_id INTEGER NOT NULL DEFAULT 0,
        last_read_id INTEGER NOT NULL DEFAULT 0,
        PRIMARY KEY (conversation_id, user_id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS messages (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        conversation_id INTEGER NOT NULL,
        sender_id INTEGER NOT NULL,
        content TEXT NOT NULL,
        msg_type INTEGER NOT NULL DEFAULT 0,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS attachments (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        owner_id INTEGER NOT NULL,
        stored_name TEXT NOT NULL,
        original_name TEXT NOT NULL,
        mime_type TEXT NOT NULL DEFAULT '',
        kind TEXT NOT NULL DEFAULT 'file',
        size INTEGER NOT NULL DEFAULT 0,
        sha256 TEXT NOT NULL DEFAULT '',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moments (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        user_id INTEGER NOT NULL,
        content TEXT NOT NULL DEFAULT '',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moment_images (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        moment_id INTEGER NOT NULL,
        attachment_id INTEGER NOT NULL,
        sort_order INTEGER NOT NULL DEFAULT 0
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moment_likes (
        moment_id INTEGER NOT NULL,
        user_id INTEGER NOT NULL,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        PRIMARY KEY (moment_id, user_id)
    )
    """,
    """
    CREATE TABLE IF NOT EXISTS moment_comments (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        moment_id INTEGER NOT NULL,
        user_id INTEGER NOT NULL,
        content TEXT NOT NULL DEFAULT '',
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
    )
    """,
]

app = Flask(__name__)
TOKENS = {}
WS_CLIENTS = {}
WS_LOOP = None


def load_config():
    if CONFIG_PATH.exists():
        config = json.loads(CONFIG_PATH.read_text(encoding="utf-8"))
        if not config.get("engine"):
            config["engine"] = "mysql" if config.get("host") else "sqlite"
        return config
    return {"engine": "sqlite", "sqlite_path": "hchat.db"}


CONFIG = load_config()
ENGINE = str(CONFIG.get("engine") or "sqlite").strip().lower()
SQLITE_MODE = ENGINE == "sqlite"
SQLITE_PATH = Path(CONFIG.get("sqlite_path") or "hchat.db")
if not SQLITE_PATH.is_absolute():
    SQLITE_PATH = BASE_DIR / SQLITE_PATH

if pymysql is not None:
    DB_ERRORS = (pymysql.MySQLError, sqlite3.Error)
    INTEGRITY_ERRORS = (pymysql.IntegrityError, sqlite3.IntegrityError)
else:
    DB_ERRORS = (sqlite3.Error,)
    INTEGRITY_ERRORS = (sqlite3.IntegrityError,)


def response(code=0, msg="ok", data=None, status=200):
    return jsonify({"code": code, "msg": msg, "data": data}), status


def _translate_sqlite_sql(sql):
    """把代码中使用的 MySQL 风格 SQL 轻量翻译为 SQLite 可执行语法。"""
    sql = sql.replace("%%", "%")

    def _date_format(match):
        column = match.group(1).strip()
        fmt = match.group(2).replace("%i", "%M")
        return f"strftime('{fmt}', {column}, 'localtime')"

    sql = re.sub(r"DATE_FORMAT\(\s*([^,]+?)\s*,\s*'([^']+)'\s*\)", _date_format, sql)
    sql = re.sub(
        r"TIMESTAMPDIFF\(\s*SECOND\s*,\s*%s\s*,\s*NOW\(\)\s*\)",
        "CAST(strftime('%s','now') AS INTEGER) - CAST(strftime('%s', %s) AS INTEGER)",
        sql,
        flags=re.IGNORECASE,
    )
    sql = sql.replace("GREATEST(", "MAX(")
    sql = re.sub(r"\bNOW\(\)", "CURRENT_TIMESTAMP", sql, flags=re.IGNORECASE)
    sql = re.sub(r"\bINSERT\s+IGNORE\s+INTO\b", "INSERT OR IGNORE INTO", sql, flags=re.IGNORECASE)
    sql = sql.replace("%s", "?")
    return sql


def _sqlite_row_factory(cursor, row):
    return {description[0]: row[index] for index, description in enumerate(cursor.description)}


class SqliteCursorWrapper:
    def __init__(self, cursor):
        self._cursor = cursor

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self._cursor.close()
        return False

    def execute(self, sql, params=()):
        self._cursor.execute(_translate_sqlite_sql(sql), params)
        return self

    def fetchone(self):
        return self._cursor.fetchone()

    def fetchall(self):
        return self._cursor.fetchall()

    @property
    def lastrowid(self):
        return self._cursor.lastrowid


class SqliteConnectionWrapper:
    def __init__(self, path):
        self._connection = sqlite3.connect(
            str(path), timeout=30, isolation_level=None, check_same_thread=False
        )
        self._connection.row_factory = _sqlite_row_factory
        self._connection.execute("PRAGMA journal_mode=WAL")
        self._connection.execute("PRAGMA busy_timeout=5000")

    def cursor(self):
        return SqliteCursorWrapper(self._connection.cursor())

    def close(self):
        self._connection.close()


@contextmanager
def mysql_server_connection():
    if pymysql is None:
        raise RuntimeError("未安装 pymysql，请切换到 SQLite 模式或安装 pymysql。")
    connection = pymysql.connect(
        host=CONFIG["host"],
        port=int(CONFIG.get("port", 3306)),
        user=CONFIG["user"],
        password=CONFIG["password"],
        charset="utf8mb4",
        autocommit=True,
        cursorclass=pymysql.cursors.DictCursor,
    )
    try:
        yield connection
    finally:
        connection.close()


@contextmanager
def db_connection():
    if SQLITE_MODE:
        connection = SqliteConnectionWrapper(SQLITE_PATH)
        try:
            yield connection
        finally:
            connection.close()
        return

    connection = pymysql.connect(
        host=CONFIG["host"],
        port=int(CONFIG.get("port", 3306)),
        user=CONFIG["user"],
        password=CONFIG["password"],
        database=CONFIG["database"],
        charset="utf8mb4",
        autocommit=True,
        cursorclass=pymysql.cursors.DictCursor,
    )
    try:
        yield connection
    finally:
        connection.close()


def _seed_demo_accounts_if_needed():
    """空库首次启动时预置两个演示账号，并建好好友关系与一条演示会话。"""
    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute("SELECT COUNT(1) AS cnt FROM users")
                row = cursor.fetchone()
                count = row["cnt"] if isinstance(row, dict) else row[0]
                if count:
                    return
                pwd_hash = generate_password_hash("123456")
                cursor.execute(
                    "INSERT INTO users(username, email, pwd_hash, nickname, avatar, signature, status) "
                    "VALUES(%s, %s, %s, %s, %s, %s, %s)",
                    ("demo", "demo@hchat.local", pwd_hash, "小满", "", "今天也要好好聊天。", 0),
                )
                demo_id = cursor.lastrowid
                cursor.execute(
                    "INSERT INTO users(username, email, pwd_hash, nickname, avatar, signature, status) "
                    "VALUES(%s, %s, %s, %s, %s, %s, %s)",
                    ("linxi", "linxi@hchat.local", pwd_hash, "林溪", "", "在的，随时可以聊。", 0),
                )
                linxi_id = cursor.lastrowid
                for a, b in ((demo_id, linxi_id), (linxi_id, demo_id)):
                    cursor.execute("INSERT INTO friends(user_id, friend_id, remark) VALUES(%s, %s, %s)", (a, b, ""))
                cursor.execute("INSERT INTO conversations(type) VALUES('private')")
                conv_id = cursor.lastrowid
                cursor.execute("INSERT INTO conversation_members(conversation_id, user_id) VALUES(%s, %s)", (conv_id, demo_id))
                cursor.execute("INSERT INTO conversation_members(conversation_id, user_id) VALUES(%s, %s)", (conv_id, linxi_id))
                for content in (
                    "嗨，小满！这是预置的演示会话，直接开始聊吧。",
                    "两个演示账号：demo 和 linxi，密码都是 123456。",
                ):
                    cursor.execute(
                        "INSERT INTO messages(conversation_id, sender_id, content, msg_type) VALUES(%s, %s, %s, 0)",
                        (conv_id, linxi_id, content),
                    )
                # 预置几条朋友圈动态，打开朋友圈不是空的
                demo_moment_id = None
                first_linxi_moment_id = None
                for owner_id, content in (
                    (linxi_id, "刚泡好今天的第二杯咖啡，继续肝项目。"),
                    (demo_id, "新版桌面端上线啦，来朋友圈打个卡～"),
                    (linxi_id, "傍晚的云好好看，记得抬头看看天。"),
                ):
                    cursor.execute(
                        "INSERT INTO moments(user_id, content) VALUES(%s, %s)",
                        (owner_id, content),
                    )
                    if owner_id == demo_id:
                        demo_moment_id = cursor.lastrowid
                    elif first_linxi_moment_id is None:
                        first_linxi_moment_id = cursor.lastrowid
                if demo_moment_id and first_linxi_moment_id:
                    cursor.execute("INSERT INTO moment_likes(moment_id, user_id) VALUES(%s, %s)", (demo_moment_id, linxi_id))
                    cursor.execute("INSERT INTO moment_likes(moment_id, user_id) VALUES(%s, %s)", (first_linxi_moment_id, demo_id))
                    cursor.execute(
                        "INSERT INTO moment_comments(moment_id, user_id, content) VALUES(%s, %s, %s)",
                        (demo_moment_id, linxi_id, "第一个赞是我点的！"),
                    )
                    cursor.execute(
                        "INSERT INTO moment_comments(moment_id, user_id, content) VALUES(%s, %s, %s)",
                        (first_linxi_moment_id, demo_id, "分我一杯～"),
                    )
                print("已创建演示账号: demo / 123456（小满）, linxi / 123456（林溪）")
    except Exception as exc:
        print("seed demo accounts skipped:", exc)


def bootstrap_database():
    UPLOAD_DIR.mkdir(parents=True, exist_ok=True)
    if SQLITE_MODE:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                for statement in SCHEMA_STATEMENTS_SQLITE:
                    cursor.execute(statement)
                cursor.execute("UPDATE users SET status = 0")
        _seed_demo_accounts_if_needed()
        return

    with mysql_server_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                f"CREATE DATABASE IF NOT EXISTS `{CONFIG['database']}` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci"
            )

    with db_connection() as connection:
        with connection.cursor() as cursor:
            for statement in SCHEMA_STATEMENTS:
                cursor.execute(statement)
            # Compat: drop historical harmful unique key
            cursor.execute(
                """
                SELECT COUNT(1) AS cnt FROM information_schema.STATISTICS
                WHERE table_schema = DATABASE()
                  AND table_name = 'friend_requests'
                  AND index_name = 'uk_pending_pair'
                """
            )
            if cursor.fetchone()["cnt"]:
                cursor.execute("ALTER TABLE friend_requests DROP INDEX uk_pending_pair")
            # 兼容旧表：添加 last_cleared_id / last_read_id
            try:
                cursor.execute(
                    "ALTER TABLE conversation_members "
                    "ADD COLUMN last_cleared_id BIGINT UNSIGNED NOT NULL DEFAULT 0 "
                    "AFTER user_id"
                )
            except Exception:
                pass
            try:
                cursor.execute(
                    "ALTER TABLE conversation_members "
                    "ADD COLUMN last_read_id BIGINT UNSIGNED NOT NULL DEFAULT 0 "
                    "AFTER last_cleared_id"
                )
            except Exception:
                pass
            try:
                cursor.execute(
                    "ALTER TABLE messages "
                    "MODIFY COLUMN content LONGTEXT NOT NULL"
                )
            except Exception:
                pass
            cursor.execute("UPDATE users SET status = 0")
    _seed_demo_accounts_if_needed()


def detect_attachment_kind(file_name, mime_type=""):
    lower_name = (file_name or "").lower()
    lower_mime = (mime_type or "").lower()
    if lower_mime.startswith("image/") or lower_name.endswith((".png", ".jpg", ".jpeg", ".bmp", ".gif", ".webp")):
        return "image"
    if lower_mime.startswith("video/") or lower_name.endswith((".mp4", ".avi", ".mov", ".mkv", ".wmv", ".webm")):
        return "video"
    return "file"


def attachment_json(attachment_row):
    return {
        "attachment_id": int(attachment_row["id"]),
        "name": attachment_row["original_name"],
        "stored_name": attachment_row["stored_name"],
        "mime": attachment_row["mime_type"],
        "kind": attachment_row["kind"],
        "size": int(attachment_row["size"] or 0),
        "url": f"/api/attachments/{int(attachment_row['id'])}/download",
    }


def get_current_user():
    if hasattr(g, "current_user"):
        return g.current_user

    auth_header = request.headers.get("Authorization", "")
    if not auth_header.startswith("Bearer "):
        return None

    token = auth_header.replace("Bearer ", "", 1).strip()
    user_id = TOKENS.get(token)
    if not user_id:
        return None

    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT id, username, email, nickname, avatar, signature, status
                FROM users
                WHERE id = %s
                """,
                (user_id,),
            )
            g.current_user = cursor.fetchone()
            return g.current_user


def require_login():
    user = get_current_user()
    if not user:
        return None, response(code=401, msg="请先登录。", status=401)
    return user, None


def ensure_conversation_with_cursor(cursor, user_id, friend_id):
    cursor.execute(
        """
        SELECT c.id
        FROM conversations c
        INNER JOIN conversation_members m1
            ON m1.conversation_id = c.id AND m1.user_id = %s
        INNER JOIN conversation_members m2
            ON m2.conversation_id = c.id AND m2.user_id = %s
        WHERE c.type = 'private'
        LIMIT 1
        """,
        (user_id, friend_id),
    )
    row = cursor.fetchone()
    if row:
        return row["id"]

    cursor.execute("INSERT INTO conversations(type) VALUES('private')")
    conversation_id = cursor.lastrowid
    cursor.execute(
        """
        INSERT IGNORE INTO conversation_members(conversation_id, user_id)
        VALUES(%s, %s), (%s, %s)
        """,
        (conversation_id, user_id, conversation_id, friend_id),
    )
    return conversation_id


def ensure_conversation(user_id, friend_id):
    with db_connection() as connection:
        with connection.cursor() as cursor:
            return ensure_conversation_with_cursor(cursor, user_id, friend_id)


def remove_token(token):
    if token:
        TOKENS.pop(token, None)


def push_event(user_ids, event):
    if WS_LOOP is None:
        return

    payload = json.dumps(event, ensure_ascii=False)
    for user_id in user_ids:
        sockets = WS_CLIENTS.get(int(user_id), set())
        for websocket in list(sockets):
            asyncio.run_coroutine_threadsafe(websocket.send(payload), WS_LOOP)


def broadcast_presence(user_id, online):
    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute("SELECT user_id FROM friends WHERE friend_id = %s", (user_id,))
            rows = cursor.fetchall()
    friend_user_ids = [row["user_id"] for row in rows]
    push_event(friend_user_ids, {
        "type": "presence",
        "user_id": int(user_id),
        "online": bool(online),
    })


def push_friends_presence(user_id):
    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT f.friend_id AS user_id, u.status
                FROM friends f
                INNER JOIN users u ON u.id = f.friend_id
                WHERE f.user_id = %s AND u.status = 1
                """,
                (int(user_id),),
            )
            rows = cursor.fetchall()
    for row in rows:
        push_event([int(user_id)], {
            "type": "presence",
            "user_id": int(row["user_id"]),
            "online": True,
        })


def set_user_online_state(user_id, online):
    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute("UPDATE users SET status = %s WHERE id = %s", (1 if online else 0, user_id))


async def websocket_handler(websocket):
    raw_path = getattr(getattr(websocket, "request", None), "path", None) or getattr(websocket, "path", "")
    parsed = urlparse(raw_path)
    query = parse_qs(parsed.query)
    token = (query.get("token") or [""])[0].strip()
    user_id = TOKENS.get(token)
    if not user_id:
        await websocket.close(code=4001, reason="unauthorized")
        return

    sockets = WS_CLIENTS.setdefault(int(user_id), set())
    sockets.add(websocket)
    set_user_online_state(int(user_id), True)
    broadcast_presence(int(user_id), True)
    push_friends_presence(int(user_id))
    try:
        async for raw_message in websocket:
            try:
                event = json.loads(raw_message)
            except (TypeError, ValueError):
                continue
            if not isinstance(event, dict) or event.get("type") != "typing":
                continue
            try:
                conversation_id = int(event.get("conversation_id") or 0)
            except (TypeError, ValueError):
                continue
            if conversation_id <= 0:
                continue
            try:
                with db_connection() as connection:
                    with connection.cursor() as cursor:
                        cursor.execute(
                            "SELECT user_id FROM conversation_members WHERE conversation_id = %s",
                            (conversation_id,),
                        )
                        member_ids = [int(row["user_id"]) for row in cursor.fetchall()]
            except Exception:
                continue
            if int(user_id) not in member_ids:
                continue
            targets = [member for member in member_ids if member != int(user_id)]
            push_event(targets, {
                "type": "typing",
                "conversation_id": conversation_id,
                "user_id": int(user_id),
            })
    except ConnectionClosed:
        pass
    except ConnectionResetError:
        pass
    except OSError:
        pass
    finally:
        sockets.discard(websocket)
        if not sockets:
            WS_CLIENTS.pop(int(user_id), None)
            set_user_online_state(int(user_id), False)
            broadcast_presence(int(user_id), False)


def run_websocket_server():
    global WS_LOOP

    async def runner():
        async with websockets.serve(websocket_handler, "127.0.0.1", 9601):
            await asyncio.Future()

    loop = asyncio.new_event_loop()
    WS_LOOP = loop
    asyncio.set_event_loop(loop)
    loop.run_until_complete(runner())


@app.get("/")
def index():
    return (
        "<h1>hchat backend is running</h1>"
        "<p>Use <code>/api/health</code> to check service status.</p>",
        200,
        {"Content-Type": "text/html; charset=utf-8"},
    )


@app.get("/api/health")
def health():
    database_name = SQLITE_PATH.name if SQLITE_MODE else CONFIG.get("database", "")
    return response(data={"service": "hchat-backend", "engine": ENGINE, "database": database_name})


@app.post("/api/register")
def register():
    payload = request.get_json(silent=True) or {}
    username = (payload.get("username") or "").strip().lower()
    email = (payload.get("email") or "").strip().lower()
    nickname = (payload.get("nickname") or "").strip()
    password = payload.get("password") or ""

    if not username or not email or not nickname or not password:
        return response(code=400, msg="注册信息未填写完整。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute("SELECT id FROM users WHERE email = %s LIMIT 1", (email,))
                if cursor.fetchone():
                    return response(code=409, msg="该邮箱已被注册。", status=409)

                cursor.execute(
                    """
                    INSERT INTO users(username, email, pwd_hash, nickname, avatar, signature, status)
                    VALUES(%s, %s, %s, %s, %s, %s, %s)
                    """,
                    (
                        username,
                        email,
                        generate_password_hash(password),
                        nickname,
                        "",
                        "这个人还没有设置签名。",
                        0,
                    ),
                )
                return response(msg="注册成功。", data={"user_id": cursor.lastrowid})
    except INTEGRITY_ERRORS as exc:
        text = str(exc).lower()
        if "email" in text:
            return response(code=409, msg="该邮箱已被注册。", status=409)
        return response(code=409, msg="该账号信息已存在。", status=409)
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/login")
def login():
    payload = request.get_json(silent=True) or {}
    account = (payload.get("username") or "").strip().lower()
    password = payload.get("password") or ""

    if not account or not password:
        return response(code=400, msg="请输入用户名、邮箱或昵称，以及密码。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    """
                    SELECT id, username, email, nickname, pwd_hash, signature
                    FROM users
                    WHERE LOWER(username) = %s
                       OR LOWER(email) = %s
                       OR LOWER(nickname) = %s
                    LIMIT 1
                    """,
                    (account, account, account),
                )
                user = cursor.fetchone()
                if not user or not check_password_hash(user["pwd_hash"], password):
                    return response(code=401, msg="账号或密码不正确。", status=401)

                old_tokens = [token for token, uid in list(TOKENS.items()) if int(uid) == int(user["id"])]
                if old_tokens:
                    push_event([int(user["id"])], {
                        "type": "session_kicked",
                        "reason": "账号已在其他设备登录。",
                    })
                    for old_token in old_tokens:
                        TOKENS.pop(old_token, None)

                token = uuid.uuid4().hex
                TOKENS[token] = int(user["id"])

                return response(
                    data={
                        "token": token,
                        "user_id": int(user["id"]),
                        "username": user["username"],
                        "nickname": user["nickname"],
                        "signature": user["signature"],
                    }
                )
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/logout")
def logout():
    user, error = require_login()
    if error:
        return error

    auth_header = request.headers.get("Authorization", "")
    token = auth_header.replace("Bearer ", "", 1).strip() if auth_header.startswith("Bearer ") else ""

    try:
        remove_token(token)
        set_user_online_state(int(user["id"]), False)
        broadcast_presence(int(user["id"]), False)
        return response(msg="已退出登录。")
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/profile")
def profile():
    user, error = require_login()
    if error:
        return error
    return response(data=user)


@app.post("/api/profile/update")
def update_profile():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    username = (payload.get("username") or user["username"]).strip().lower()
    nickname = (payload.get("nickname") or "").strip()
    signature = (payload.get("signature") or "").strip()

    if not username:
        return response(code=400, msg="用户名不能为空。", status=400)
    if not nickname:
        return response(code=400, msg="昵称不能为空。", status=400)
    if len(signature) > 255:
        return response(code=400, msg="签名不能超过 255 个字符。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    """
                    SELECT id
                    FROM users
                    WHERE id <> %s AND (username = %s OR nickname = %s)
                    LIMIT 1
                    """,
                    (user["id"], username, nickname),
                )
                if cursor.fetchone():
                    return response(code=409, msg="用户名或昵称已被使用。", status=409)

                cursor.execute(
                    """
                    UPDATE users
                    SET username = %s, nickname = %s, signature = %s
                    WHERE id = %s
                    """,
                    (username, nickname, signature, user["id"]),
                )

                cursor.execute(
                    """
                    SELECT id, username, email, nickname, avatar, signature, status
                    FROM users
                    WHERE id = %s
                    """,
                    (user["id"],),
                )
                g.current_user = cursor.fetchone()
                return response(msg="资料已更新。", data=g.current_user)
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/friends")
def friends():
    user, error = require_login()
    if error:
        return error

    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT
                    u.id AS user_id,
                    u.username,
                    u.nickname,
                    u.signature,
                    u.status,
                    f.remark
                FROM friends f
                INNER JOIN users u ON u.id = f.friend_id
                WHERE f.user_id = %s
                ORDER BY u.status DESC, u.nickname ASC, u.username ASC
                """,
                (user["id"],),
            )
            return response(data=cursor.fetchall())


@app.get("/api/friend-requests/count")
def friend_requests_count():
    user, error = require_login()
    if error:
        return error

    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                "SELECT COUNT(*) AS total FROM friend_requests WHERE receiver_id = %s AND status = 'pending'",
                (user["id"],),
            )
            row = cursor.fetchone()
            return response(data={"count": int(row["total"])})


@app.post("/api/friends/remove")
def remove_friend():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    friend_id = int(payload.get("friend_id") or 0)
    if friend_id <= 0:
        return response(code=400, msg="好友 ID 无效。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute("DELETE FROM friends WHERE user_id = %s AND friend_id = %s", (user["id"], friend_id))
                cursor.execute("DELETE FROM friends WHERE user_id = %s AND friend_id = %s", (friend_id, user["id"]))
                cursor.execute(
                    """
                    UPDATE friend_requests
                    SET status = 'rejected', handled_at = NOW()
                    WHERE (
                        (requester_id = %s AND receiver_id = %s)
                        OR (requester_id = %s AND receiver_id = %s)
                    )
                    AND status = 'pending'
                    """,
                    (user["id"], friend_id, friend_id, user["id"]),
                )
                # 删除好友时保留会话和消息，以便还能清空聊天记录
        push_event([int(user["id"]), friend_id], {
            "type": "friend_removed",
            "user_id": int(user["id"]),
            "friend_id": int(friend_id),
        })
        return response(msg="好友已删除。")
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/user/search")
def search_user():
    user, error = require_login()
    if error:
        return error

    keyword = (request.args.get("q") or "").strip().lower()
    if not keyword:
        return response(data=[])

    pattern = f"%{keyword}%"
    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT id, username, nickname, avatar, signature, status
                FROM users
                WHERE id <> %s
                  AND (
                    LOWER(username) LIKE %s
                    OR LOWER(email) LIKE %s
                    OR LOWER(nickname) LIKE %s
                  )
                ORDER BY nickname ASC, username ASC
                LIMIT 10
                """,
                (user["id"], pattern, pattern, pattern),
            )
            return response(data=cursor.fetchall())


@app.post("/api/friend-requests")
def add_friend():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    friend_id = int(payload.get("friend_id") or 0)
    message = (payload.get("message") or "").strip() or "来自 HChat 桌面端的好友申请。"

    if friend_id <= 0 or friend_id == int(user["id"]):
        return response(code=400, msg="好友 ID 无效。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute("SELECT id FROM users WHERE id = %s", (friend_id,))
                if not cursor.fetchone():
                    return response(code=404, msg="没有找到目标用户。", status=404)

                cursor.execute(
                    "SELECT id FROM friends WHERE user_id = %s AND friend_id = %s LIMIT 1",
                    (user["id"], friend_id),
                )
                if cursor.fetchone():
                    conversation_id = ensure_conversation(int(user["id"]), friend_id)
                    return response(msg="你们已经是好友了。", data={"conversation_id": conversation_id})

                cursor.execute(
                    """
                    SELECT id
                    FROM friend_requests
                    WHERE requester_id = %s AND receiver_id = %s AND status = 'pending'
                    LIMIT 1
                    """,
                    (user["id"], friend_id),
                )
                if cursor.fetchone():
                    return response(code=409, msg="好友申请已经发送过了。", status=409)

                cursor.execute(
                    """
                    SELECT id
                    FROM friend_requests
                    WHERE requester_id = %s AND receiver_id = %s AND status = 'pending'
                    LIMIT 1
                    """,
                    (friend_id, user["id"]),
                )
                reverse_request = cursor.fetchone()
                if reverse_request:
                    cursor.execute(
                        "UPDATE friend_requests SET status = 'accepted', handled_at = NOW() WHERE id = %s",
                        (reverse_request["id"],),
                    )
                    cursor.execute(
                        "INSERT IGNORE INTO friends(user_id, friend_id, remark) VALUES(%s, %s, %s)",
                        (user["id"], friend_id, ""),
                    )
                    cursor.execute(
                        "INSERT IGNORE INTO friends(user_id, friend_id, remark) VALUES(%s, %s, %s)",
                        (friend_id, user["id"], ""),
                    )
                    conversation_id = ensure_conversation(int(user["id"]), friend_id)
                    push_event([int(user["id"]), friend_id], {
                        "type": "friend_accept",
                        "user_id": int(user["id"]),
                        "friend_id": int(friend_id),
                        "conversation_id": int(conversation_id),
                    })
                    return response(msg="已自动同意对方的好友申请，你们现在是好友了。", data={"conversation_id": conversation_id})

                cursor.execute(
                    """
                    INSERT INTO friend_requests(requester_id, receiver_id, message, status)
                    VALUES(%s, %s, %s, 'pending')
                    """,
                    (user["id"], friend_id, message),
                )
                push_event([friend_id], {
                    "type": "friend_request",
                    "requester_id": int(user["id"]),
                })
                return response(msg="好友申请已发送。", data={"request_id": cursor.lastrowid})
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/friend-requests")
def list_friend_requests():
    user, error = require_login()
    if error:
        return error

    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT
                    fr.id AS request_id,
                    fr.requester_id,
                    u.username AS requester_username,
                    u.nickname AS requester_nickname,
                    fr.message,
                    DATE_FORMAT(fr.created_at, '%%Y-%%m-%%d %%H:%%i') AS created_at
                FROM friend_requests fr
                INNER JOIN users u ON u.id = fr.requester_id
                WHERE fr.receiver_id = %s AND fr.status = 'pending'
                ORDER BY fr.created_at DESC
                """,
                (user["id"],),
            )
            return response(data=cursor.fetchall())


@app.post("/api/friend-requests/<int:request_id>")
def handle_friend_request(request_id):
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    action = (payload.get("action") or "").strip().lower()
    if action not in {"accept", "reject"}:
        return response(code=400, msg="操作无效。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    """
                    SELECT id, requester_id, receiver_id, status
                    FROM friend_requests
                    WHERE id = %s
                    LIMIT 1
                    """,
                    (request_id,),
                )
                friend_request = cursor.fetchone()
                if not friend_request:
                    return response(code=404, msg="没有找到这条好友申请。", status=404)
                if int(friend_request["receiver_id"]) != int(user["id"]):
                    return response(code=403, msg="你没有权限处理这条申请。", status=403)
                if friend_request["status"] != "pending":
                    return response(code=409, msg="这条申请已经处理过了。", status=409)

                requester_id = int(friend_request["requester_id"])
                if action == "reject":
                    cursor.execute(
                        "UPDATE friend_requests SET status = 'rejected', handled_at = NOW() WHERE id = %s",
                        (request_id,),
                    )
                    push_event([requester_id], {
                        "type": "friend_reject",
                        "request_id": int(request_id),
                    })
                    return response(msg="已拒绝好友申请。")

                cursor.execute(
                    "UPDATE friend_requests SET status = 'accepted', handled_at = NOW() WHERE id = %s",
                    (request_id,),
                )
                cursor.execute(
                    """
                    UPDATE friend_requests
                    SET status = 'accepted', handled_at = NOW()
                    WHERE requester_id = %s AND receiver_id = %s AND status = 'pending' AND id <> %s
                    """,
                    (requester_id, user["id"], request_id),
                )
                cursor.execute(
                    "INSERT IGNORE INTO friends(user_id, friend_id, remark) VALUES(%s, %s, %s)",
                    (user["id"], requester_id, ""),
                )
                cursor.execute(
                    "INSERT IGNORE INTO friends(user_id, friend_id, remark) VALUES(%s, %s, %s)",
                    (requester_id, user["id"], ""),
                )
                conversation_id = ensure_conversation_with_cursor(cursor, int(user["id"]), requester_id)
                push_event([int(user["id"]), requester_id], {
                    "type": "friend_accept",
                    "user_id": int(user["id"]),
                    "friend_id": requester_id,
                    "conversation_id": int(conversation_id),
                })
                return response(msg="已同意好友申请。", data={"conversation_id": conversation_id})
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/conversations")
def conversations():
    user, error = require_login()
    if error:
        return error

    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT
                    c.id AS conversation_id,
                    peer.id AS peer_id,
                    peer.username AS peer_username,
                    peer.nickname AS peer_nickname,
                    peer.status AS peer_status,
                    COALESCE(last_msg.content, '') AS last_content,
                    COALESCE(DATE_FORMAT(last_msg.created_at, '%%m-%%d %%H:%%i'), '') AS last_time,
                    (SELECT COUNT(*) FROM messages m3
                     WHERE m3.conversation_id = c.id
                       AND m3.id > GREATEST(COALESCE(self_member.last_read_id, 0), COALESCE(self_member.last_cleared_id, 0))
                    ) AS unread_count
                FROM conversation_members self_member
                INNER JOIN conversations c ON c.id = self_member.conversation_id
                INNER JOIN conversation_members peer_member
                    ON peer_member.conversation_id = c.id
                   AND peer_member.user_id <> self_member.user_id
                INNER JOIN users peer ON peer.id = peer_member.user_id
                LEFT JOIN messages last_msg
                    ON last_msg.id = (
                        SELECT m2.id
                        FROM messages m2
                        WHERE m2.conversation_id = c.id
                          AND m2.id > COALESCE(self_member.last_cleared_id, 0)
                        ORDER BY m2.id DESC
                        LIMIT 1
                    )
                WHERE self_member.user_id = %s
                ORDER BY COALESCE(last_msg.created_at, c.created_at) DESC
                """,
                (user["id"],),
            )
            return response(data=cursor.fetchall())


@app.post("/api/conversations/<int:conversation_id>/read")
def mark_conversation_read(conversation_id):
    user, error = require_login()
    if error:
        return error

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    "SELECT MAX(id) AS max_id FROM messages WHERE conversation_id = %s",
                    (conversation_id,),
                )
                row = cursor.fetchone()
                max_id = int(row["max_id"]) if row and row["max_id"] else 0
                cursor.execute(
                    "UPDATE conversation_members SET last_read_id = %s WHERE conversation_id = %s AND user_id = %s",
                    (max_id, conversation_id, user["id"]),
                )
                return response(msg="已标记为已读。", data={"last_read_id": max_id})
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/conversations/start")
def start_conversation():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    friend_id = int(payload.get("friend_id") or 0)
    if friend_id <= 0:
        return response(code=400, msg="好友 ID 无效。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    "SELECT id, username, nickname, status FROM users WHERE id = %s",
                    (friend_id,),
                )
                friend = cursor.fetchone()
                if not friend:
                    return response(code=404, msg="没有找到这位好友。", status=404)

                cursor.execute(
                    "SELECT id FROM friends WHERE user_id = %s AND friend_id = %s LIMIT 1",
                    (user["id"], friend_id),
                )
                if not cursor.fetchone():
                    return response(code=403, msg="成为好友后才能聊天。", status=403)

                conversation_id = ensure_conversation_with_cursor(cursor, int(user["id"]), friend_id)
                return response(data={
                    "conversation_id": int(conversation_id),
                    "peer_id": int(friend_id),
                    "peer_username": friend["username"],
                    "peer_nickname": friend["nickname"],
                    "peer_status": int(friend["status"] or 0),
                    "last_content": "",
                    "last_time": "",
                    "unread_count": 0,
                })
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/messages/history/<int:conversation_id>")
def message_history(conversation_id):
    user, error = require_login()
    if error:
        return error

    limit = max(1, min(int(request.args.get("limit", 50)), 200))
    after_id = max(0, int(request.args.get("after_id", 0)))
    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT 1
                FROM conversation_members
                WHERE conversation_id = %s AND user_id = %s
                """,
                (conversation_id, user["id"]),
            )
            if not cursor.fetchone():
                return response(code=403, msg="你不在这个会话中。", status=403)

            # 获取当前用户的清空点
            cursor.execute(
                "SELECT last_cleared_id FROM conversation_members "
                "WHERE conversation_id = %s AND user_id = %s",
                (conversation_id, user["id"]),
            )
            clear_row = cursor.fetchone()
            last_cleared_id = int(clear_row["last_cleared_id"]) if clear_row else 0
            effective_after = max(after_id, last_cleared_id)

            cursor.execute(
                """
                SELECT
                    m.id AS message_id,
                    m.sender_id,
                    u.nickname AS sender_name,
                    m.content,
                    m.msg_type,
                    DATE_FORMAT(m.created_at, '%%Y-%%m-%%d %%H:%%i') AS created_at
                FROM messages m
                INNER JOIN users u ON u.id = m.sender_id
                WHERE m.conversation_id = %s
                  AND m.id > %s
                ORDER BY m.id ASC
                LIMIT %s
                """,
                (conversation_id, effective_after, limit),
            )
            return response(data=cursor.fetchall())


@app.post("/api/attachments/upload")
def upload_attachment():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    file_name = (payload.get("name") or "").strip()
    data = payload.get("data") or ""
    mime_type = (payload.get("mime") or "").strip()

    if not file_name or not data:
        return response(code=400, msg="附件参数无效。", status=400)

    try:
        binary = base64.b64decode(data.encode("utf-8"), validate=True)
    except Exception:
        return response(code=400, msg="附件内容损坏，无法解析。", status=400)

    suffix = Path(file_name).suffix or ""
    stored_name = f"{uuid.uuid4().hex}{suffix}"
    stored_path = UPLOAD_DIR / stored_name
    stored_path.write_bytes(binary)

    if not mime_type:
        mime_type = mimetypes.guess_type(file_name)[0] or "application/octet-stream"

    kind = detect_attachment_kind(file_name, mime_type)
    sha256 = hashlib.sha256(binary).hexdigest()

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    """
                    INSERT INTO attachments(owner_id, stored_name, original_name, mime_type, kind, size, sha256)
                    VALUES(%s, %s, %s, %s, %s, %s, %s)
                    """,
                    (user["id"], stored_name, file_name, mime_type, kind, len(binary), sha256),
                )
                attachment_id = cursor.lastrowid
                cursor.execute("SELECT * FROM attachments WHERE id = %s", (attachment_id,))
                row = cursor.fetchone()
                return response(data=attachment_json(row))
    except DB_ERRORS as exc:
        try:
            stored_path.unlink(missing_ok=True)
        except Exception:
            pass
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.get("/api/attachments/<int:attachment_id>/download")
def download_attachment(attachment_id):
    user, error = require_login()
    if error:
        return error

    with db_connection() as connection:
        with connection.cursor() as cursor:
            cursor.execute(
                """
                SELECT a.*
                FROM attachments a
                WHERE a.id = %s
                LIMIT 1
                """,
                (attachment_id,),
            )
            attachment = cursor.fetchone()
            if not attachment:
                return response(code=404, msg="附件不存在。", status=404)

            # 权限校验：附件所有者、所在会话成员、或朋友圈可见好友有权下载
            if int(attachment["owner_id"]) != int(user["id"]):
                cursor.execute(
                    """
                    SELECT 1
                    FROM messages m
                    INNER JOIN conversation_members cm ON cm.conversation_id = m.conversation_id
                    WHERE cm.user_id = %s
                      AND m.content LIKE %s
                    LIMIT 1
                    """,
                    (user["id"], f'%"attachment_id": {attachment_id}%'),
                )
                allowed = cursor.fetchone() is not None
                if not allowed:
                    cursor.execute(
                        """
                        SELECT 1
                        FROM moment_images mi
                        INNER JOIN moments m ON m.id = mi.moment_id
                        WHERE mi.attachment_id = %s
                          AND (
                            m.user_id = %s
                            OR EXISTS (
                                SELECT 1 FROM friends f
                                WHERE f.user_id = %s AND f.friend_id = m.user_id
                            )
                          )
                        LIMIT 1
                        """,
                        (attachment_id, user["id"], user["id"]),
                    )
                    allowed = cursor.fetchone() is not None
                if not allowed:
                    return response(code=403, msg="无权访问该附件。", status=403)

    stored_path = UPLOAD_DIR / attachment["stored_name"]
    if not stored_path.exists():
        return response(code=404, msg="附件文件不存在。", status=404)

    return send_file(
        stored_path,
        mimetype=attachment["mime_type"] or "application/octet-stream",
        as_attachment=True,
        download_name=attachment["original_name"],
        conditional=True,
    )


@app.post("/api/messages/send")
def send_message():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    receiver_id = int(payload.get("receiver_id") or 0)
    content = (payload.get("content") or "").strip()

    if receiver_id <= 0 or not content:
        return response(code=400, msg="消息参数无效。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute("SELECT id FROM users WHERE id = %s", (receiver_id,))
                if not cursor.fetchone():
                    return response(code=404, msg="没有找到接收方。", status=404)

                cursor.execute(
                    "SELECT id FROM friends WHERE user_id = %s AND friend_id = %s LIMIT 1",
                    (user["id"], receiver_id),
                )
                if not cursor.fetchone():
                    return response(code=403, msg="成为好友后才能发送消息。", status=403)

                conversation_id = ensure_conversation_with_cursor(cursor, int(user["id"]), receiver_id)
                cursor.execute(
                    """
                    INSERT INTO messages(conversation_id, sender_id, content, msg_type)
                    VALUES(%s, %s, %s, %s)
                    """,
                    (conversation_id, user["id"], content, 0),
                )
                message_id = cursor.lastrowid
                cursor.execute(
                    """
                    SELECT DATE_FORMAT(created_at, '%%Y-%%m-%%d %%H:%%i') AS created_at
                    FROM messages
                    WHERE id = %s
                    """,
                    (message_id,),
                )
                row = cursor.fetchone()
                event = {
                    "type": "message",
                    "conversation_id": int(conversation_id),
                    "message": {
                        "message_id": int(message_id),
                        "sender_id": int(user["id"]),
                        "sender_name": user["nickname"] or user["username"],
                        "content": content,
                        "created_at": row["created_at"],
                    },
                }
                push_event([int(user["id"]), receiver_id], event)
                return response(
                    data={
                        "message_id": message_id,
                        "conversation_id": conversation_id,
                        "created_at": row["created_at"],
                    }
                )
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/messages/recall/<int:message_id>")
def recall_message(message_id):
    user, error = require_login()
    if error:
        return error

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    """
                    SELECT m.id, m.sender_id, m.conversation_id, m.created_at
                    FROM messages m
                    INNER JOIN conversation_members cm
                        ON cm.conversation_id = m.conversation_id AND cm.user_id = %s
                    WHERE m.id = %s
                    LIMIT 1
                    """,
                    (user["id"], message_id),
                )
                message = cursor.fetchone()
                if not message:
                    return response(code=404, msg="没有找到这条消息。", status=404)
                if int(message["sender_id"]) != int(user["id"]):
                    return response(code=403, msg="只能撤回自己发送的消息。", status=403)

                cursor.execute(
                    "SELECT TIMESTAMPDIFF(SECOND, %s, NOW()) AS age_seconds",
                    (message["created_at"],),
                )
                age_row = cursor.fetchone()
                if age_row and int(age_row["age_seconds"] or 0) > 180:
                    return response(code=409, msg="消息只能在 3 分钟内撤回。", status=409)

                cursor.execute(
                    "UPDATE messages SET content = %s, msg_type = 9 WHERE id = %s",
                    ("[recalled]", message_id),
                )
                cursor.execute(
                    "SELECT user_id FROM conversation_members WHERE conversation_id = %s",
                    (message["conversation_id"],),
                )
                members = [int(row["user_id"]) for row in cursor.fetchall() if int(row["user_id"]) != int(user["id"])]
                push_event(members, {
                    "type": "message_recalled",
                    "conversation_id": int(message["conversation_id"]),
                    "message_id": int(message_id),
                })
                return response(msg="消息已撤回。")
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/messages/clear/<int:conversation_id>")
def clear_messages(conversation_id):
    user, error = require_login()
    if error:
        return error

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    "SELECT 1 FROM conversation_members WHERE conversation_id = %s AND user_id = %s",
                    (conversation_id, user["id"]),
                )
                if not cursor.fetchone():
                    return response(code=403, msg="你不在这个会话中。", status=403)

                # 获取该会话最新的消息 ID，设为当前用户的清空点
                cursor.execute(
                    "SELECT MAX(id) AS max_id FROM messages WHERE conversation_id = %s",
                    (conversation_id,),
                )
                row = cursor.fetchone()
                max_id = int(row["max_id"]) if row and row["max_id"] else 0
                cursor.execute(
                    "UPDATE conversation_members SET last_cleared_id = %s WHERE conversation_id = %s AND user_id = %s",
                    (max_id, conversation_id, user["id"]),
                )
                return response(msg="聊天记录已清空。")
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


# ---------------------------- 朋友圈 ----------------------------

def _find_visible_moment(cursor, viewer_id, moment_id):
    cursor.execute(
        """
        SELECT m.id, m.user_id
        FROM moments m
        WHERE m.id = %s
          AND (
            m.user_id = %s
            OR EXISTS (
                SELECT 1 FROM friends f
                WHERE f.user_id = %s AND f.friend_id = m.user_id
            )
          )
        LIMIT 1
        """,
        (moment_id, viewer_id, viewer_id),
    )
    return cursor.fetchone()


def _moment_payload(cursor, moment_id, viewer_id):
    cursor.execute(
        """
        SELECT m.id AS moment_id, m.user_id, m.content,
               DATE_FORMAT(m.created_at, '%%Y-%%m-%%d %%H:%%i:%%S') AS created_at,
               u.username, u.nickname
        FROM moments m
        INNER JOIN users u ON u.id = m.user_id
        WHERE m.id = %s
        LIMIT 1
        """,
        (moment_id,),
    )
    row = cursor.fetchone()
    if not row:
        return None
    cursor.execute(
        """
        SELECT mi.attachment_id
        FROM moment_images mi
        WHERE mi.moment_id = %s
        ORDER BY mi.sort_order ASC, mi.id ASC
        """,
        (moment_id,),
    )
    images = [
        {
            "attachment_id": int(image["attachment_id"]),
            "url": f"/api/attachments/{int(image['attachment_id'])}/download",
        }
        for image in cursor.fetchall()
    ]
    cursor.execute(
        """
        SELECT ml.user_id, u.username, u.nickname
        FROM moment_likes ml
        INNER JOIN users u ON u.id = ml.user_id
        WHERE ml.moment_id = %s
        ORDER BY ml.created_at ASC
        """,
        (moment_id,),
    )
    likes = [
        {
            "user_id": int(like["user_id"]),
            "username": like["username"],
            "nickname": like["nickname"] or like["username"],
        }
        for like in cursor.fetchall()
    ]
    cursor.execute(
        """
        SELECT mc.id AS comment_id, mc.user_id, mc.content,
               DATE_FORMAT(mc.created_at, '%%m-%%d %%H:%%i') AS created_at,
               u.username, u.nickname
        FROM moment_comments mc
        INNER JOIN users u ON u.id = mc.user_id
        WHERE mc.moment_id = %s
        ORDER BY mc.id ASC
        """,
        (moment_id,),
    )
    comments = [
        {
            "comment_id": int(comment["comment_id"]),
            "user_id": int(comment["user_id"]),
            "username": comment["username"],
            "nickname": comment["nickname"] or comment["username"],
            "content": comment["content"],
            "created_at": comment["created_at"] or "",
        }
        for comment in cursor.fetchall()
    ]
    viewer = int(viewer_id)
    return {
        "moment_id": int(row["moment_id"]),
        "user_id": int(row["user_id"]),
        "username": row["username"],
        "nickname": row["nickname"] or row["username"],
        "content": row["content"] or "",
        "created_at": row["created_at"] or "",
        "images": images,
        "likes": likes,
        "like_count": len(likes),
        "liked": any(int(like["user_id"]) == viewer for like in likes),
        "comments": comments,
        "comment_count": len(comments),
        "is_mine": int(row["user_id"]) == viewer,
    }


@app.get("/api/moments")
def list_moments():
    user, error = require_login()
    if error:
        return error

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute(
                    """
                    SELECT m.id
                    FROM moments m
                    WHERE m.user_id = %s
                       OR EXISTS (
                           SELECT 1 FROM friends f
                           WHERE f.user_id = %s AND f.friend_id = m.user_id
                       )
                    ORDER BY m.id DESC
                    LIMIT 100
                    """,
                    (user["id"], user["id"]),
                )
                moment_ids = [int(row["id"]) for row in cursor.fetchall()]
                moments = []
                for moment_id in moment_ids:
                    payload = _moment_payload(cursor, moment_id, user["id"])
                    if payload:
                        moments.append(payload)
                return response(data=moments)
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/moments")
def create_moment():
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    content = (payload.get("content") or "").strip()
    raw_ids = payload.get("attachment_ids") or []
    attachment_ids = []
    if isinstance(raw_ids, list):
        for value in raw_ids[:9]:
            try:
                number = int(value)
            except (TypeError, ValueError):
                continue
            if number > 0 and number not in attachment_ids:
                attachment_ids.append(number)

    if not content and not attachment_ids:
        return response(code=400, msg="写点什么，或者选一张图片吧。", status=400)
    if len(content) > 500:
        return response(code=400, msg="动态内容最多 500 个字。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                owned_ids = []
                for attachment_id in attachment_ids:
                    cursor.execute(
                        "SELECT 1 FROM attachments WHERE id = %s AND owner_id = %s",
                        (attachment_id, user["id"]),
                    )
                    if cursor.fetchone():
                        owned_ids.append(attachment_id)
                cursor.execute(
                    "INSERT INTO moments(user_id, content) VALUES(%s, %s)",
                    (user["id"], content),
                )
                moment_id = cursor.lastrowid
                for index, attachment_id in enumerate(owned_ids):
                    cursor.execute(
                        "INSERT INTO moment_images(moment_id, attachment_id, sort_order) VALUES(%s, %s, %s)",
                        (moment_id, attachment_id, index),
                    )
                return response(msg="动态已发布。", data=_moment_payload(cursor, moment_id, user["id"]))
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/moments/<int:moment_id>/like")
def toggle_moment_like(moment_id):
    user, error = require_login()
    if error:
        return error

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                if not _find_visible_moment(cursor, user["id"], moment_id):
                    return response(code=404, msg="这条动态不见了。", status=404)
                cursor.execute(
                    "SELECT 1 FROM moment_likes WHERE moment_id = %s AND user_id = %s",
                    (moment_id, user["id"]),
                )
                liked = cursor.fetchone() is not None
                if liked:
                    cursor.execute(
                        "DELETE FROM moment_likes WHERE moment_id = %s AND user_id = %s",
                        (moment_id, user["id"]),
                    )
                else:
                    cursor.execute(
                        "INSERT INTO moment_likes(moment_id, user_id) VALUES(%s, %s)",
                        (moment_id, user["id"]),
                    )
                cursor.execute(
                    "SELECT COUNT(*) AS total FROM moment_likes WHERE moment_id = %s",
                    (moment_id,),
                )
                total = int(cursor.fetchone()["total"])
                return response(data={"liked": not liked, "like_count": total})
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/moments/<int:moment_id>/comment")
def add_moment_comment(moment_id):
    user, error = require_login()
    if error:
        return error

    payload = request.get_json(silent=True) or {}
    content = (payload.get("content") or "").strip()
    if not content:
        return response(code=400, msg="评论内容不能为空。", status=400)
    if len(content) > 300:
        return response(code=400, msg="评论最多 300 个字。", status=400)

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                if not _find_visible_moment(cursor, user["id"], moment_id):
                    return response(code=404, msg="这条动态不见了。", status=404)
                cursor.execute(
                    "INSERT INTO moment_comments(moment_id, user_id, content) VALUES(%s, %s, %s)",
                    (moment_id, user["id"], content),
                )
                comment_id = cursor.lastrowid
                cursor.execute(
                    """
                    SELECT mc.id AS comment_id, mc.user_id, mc.content,
                           DATE_FORMAT(mc.created_at, '%%m-%%d %%H:%%i') AS created_at,
                           u.username, u.nickname
                    FROM moment_comments mc
                    INNER JOIN users u ON u.id = mc.user_id
                    WHERE mc.id = %s
                    """,
                    (comment_id,),
                )
                comment = cursor.fetchone()
                return response(msg="评论已发送。", data={
                    "comment_id": int(comment["comment_id"]),
                    "user_id": int(comment["user_id"]),
                    "username": comment["username"],
                    "nickname": comment["nickname"] or comment["username"],
                    "content": comment["content"],
                    "created_at": comment["created_at"] or "",
                    "moment": _moment_payload(cursor, moment_id, user["id"]),
                })
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


@app.post("/api/moments/<int:moment_id>/delete")
def delete_moment(moment_id):
    user, error = require_login()
    if error:
        return error

    try:
        with db_connection() as connection:
            with connection.cursor() as cursor:
                cursor.execute("SELECT user_id FROM moments WHERE id = %s", (moment_id,))
                row = cursor.fetchone()
                if not row:
                    return response(code=404, msg="这条动态不见了。", status=404)
                if int(row["user_id"]) != int(user["id"]):
                    return response(code=403, msg="只能删除自己发布的动态。", status=403)
                cursor.execute("DELETE FROM moment_comments WHERE moment_id = %s", (moment_id,))
                cursor.execute("DELETE FROM moment_likes WHERE moment_id = %s", (moment_id,))
                cursor.execute("DELETE FROM moment_images WHERE moment_id = %s", (moment_id,))
                cursor.execute("DELETE FROM moments WHERE id = %s", (moment_id,))
                return response(msg="动态已删除。")
    except DB_ERRORS as exc:
        return response(code=500, msg=f"数据库错误：{exc}", status=500)


if __name__ == "__main__":
    bootstrap_database()
    ws_thread = threading.Thread(target=run_websocket_server, daemon=True)
    ws_thread.start()
    app.run(host="127.0.0.1", port=9600, debug=False)
