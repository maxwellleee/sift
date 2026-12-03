#!/usr/bin/env python3
"""Thin MCP server that proxies Sift's localhost HTTP API.

Tools:
  - search_files: hybrid/keyword/semantic search
  - read_file_snippet: fetch a chunk snippet by path + chunk_index
"""

from __future__ import annotations

import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request
from typing import Any

HOST = os.environ.get("SIFT_HOST", "127.0.0.1")
PORT = int(os.environ.get("SIFT_PORT", "7438"))
BASE = f"http://{HOST}:{PORT}"


def _http_json(method: str, path: str, body: dict[str, Any] | None = None) -> dict[str, Any]:
    data = None if body is None else json.dumps(body).encode("utf-8")
    req = urllib.request.Request(
        BASE + path,
        data=data,
        method=method,
        headers={"Content-Type": "application/json"} if body is not None else {},
    )
    try:
        with urllib.request.urlopen(req, timeout=60) as resp:
            return json.loads(resp.read().decode("utf-8"))
    except urllib.error.URLError as e:
        return {"error": f"Sift HTTP unreachable at {BASE}: {e}"}


def search_files(query: str, limit: int = 10, mode: str = "hybrid") -> dict[str, Any]:
    return _http_json("POST", "/search", {"query": query, "limit": limit, "mode": mode})


def read_file_snippet(path: str, chunk_index: int = 0) -> dict[str, Any]:
    q = urllib.parse.urlencode({"path": path, "chunk_index": chunk_index})
    return _http_json("GET", f"/snippet?{q}")


# Minimal stdio MCP-ish loop (JSON-RPC style) so agents can call tools without
# requiring the full SDK at build time. If `mcp` is installed, prefer that.
def _run_stdio_fallback() -> None:
    print("Sift MCP shim ready (stdio JSON lines).", file=sys.stderr)
    print(
        json.dumps(
            {
                "tools": [
                    {
                        "name": "search_files",
                        "description": "Search local files via Sift (hybrid/keyword/semantic)",
                        "inputSchema": {
                            "type": "object",
                            "properties": {
                                "query": {"type": "string"},
                                "limit": {"type": "integer", "default": 10},
                                "mode": {
                                    "type": "string",
                                    "enum": ["hybrid", "keyword", "semantic"],
                                    "default": "hybrid",
                                },
                            },
                            "required": ["query"],
                        },
                    },
                    {
                        "name": "read_file_snippet",
                        "description": "Read an indexed chunk snippet by path",
                        "inputSchema": {
                            "type": "object",
                            "properties": {
                                "path": {"type": "string"},
                                "chunk_index": {"type": "integer", "default": 0},
                            },
                            "required": ["path"],
                        },
                    },
                ]
            }
        ),
        flush=True,
    )
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except json.JSONDecodeError:
            print(json.dumps({"error": "invalid json"}), flush=True)
            continue
        tool = msg.get("tool") or msg.get("name")
        args = msg.get("arguments") or msg.get("args") or {}
        if tool == "search_files":
            print(json.dumps(search_files(**args)), flush=True)
        elif tool == "read_file_snippet":
            print(json.dumps(read_file_snippet(**args)), flush=True)
        else:
            print(json.dumps({"error": f"unknown tool: {tool}"}), flush=True)


def _run_mcp_sdk() -> None:
    from mcp.server.fastmcp import FastMCP

    mcp = FastMCP("sift")

    @mcp.tool()
    def search_files_tool(query: str, limit: int = 10, mode: str = "hybrid") -> str:
        """Search local files with Sift (hybrid keyword + semantic)."""
        return json.dumps(search_files(query=query, limit=limit, mode=mode), indent=2)

    @mcp.tool()
    def read_file_snippet_tool(path: str, chunk_index: int = 0) -> str:
        """Read a Sift-indexed chunk snippet."""
        return json.dumps(read_file_snippet(path=path, chunk_index=chunk_index), indent=2)

    mcp.run(transport="stdio")


def main() -> None:
    try:
        import mcp  # noqa: F401

        _run_mcp_sdk()
    except Exception:
        _run_stdio_fallback()


if __name__ == "__main__":
    main()
