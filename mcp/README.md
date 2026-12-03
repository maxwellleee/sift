# Sift MCP server

Thin Python MCP shim that calls Sift's localhost HTTP API.

## Setup

```bash
# terminal 1
sift serve

# terminal 2
pip install -r mcp/requirements.txt
python mcp/sift_mcp.py
```

Environment: `SIFT_HOST` (default `127.0.0.1`), `SIFT_PORT` (default `7438`).

## Tools

- `search_files(query, limit=10, mode="hybrid")`
- `read_file_snippet(path, chunk_index=0)`

If the `mcp` package is unavailable, the script falls back to a simple stdin/stdout JSON tool loop for smoke testing.
