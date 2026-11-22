# Protocol

Message format shared by the server and its clients. It is independent of the
transport (Unix socket, TCP).

## Frame

Every message is a single frame:

| Offset              | Size           | Field          | Description                      |
|---------------------|----------------|----------------|----------------------------------|
| 0                   | 4              | `json_size`    | `u32`, little-endian             |
| 4                   | 4              | `payload_size` | `u32`, little-endian             |
| 8                   | `json_size`    | `json`         | UTF-8 JSON object                |
| 8 + `json_size`     | `payload_size` | `payload`      | Raw bytes, may be empty          |

```
+-----------+--------------+------------------+---------------------+
| json_size | payload_size | json             | payload             |
| u32 LE    | u32 LE       | json_size bytes  | payload_size bytes  |
+-----------+--------------+------------------+---------------------+
```

- `json` carries metadata only: command, arguments, status, errors.
- `payload` carries raw data only (file contents). It is never parsed as JSON.
- Neither part is terminated; both are delimited only by their sizes.

## Limits

| Field          | Maximum           |
|----------------|-------------------|
| `json_size`    | 1 MiB (1048576)   |
| `payload_size` | 1 MiB (1048576)   |

- A sender must not send a frame exceeding a limit.
- A receiver that reads a size exceeding a limit closes the connection.

## Messages

The client sends a request frame and waits for one response frame.

Request:

```json
{"cmd": "<name>", ...arguments}
```

Response:

```json
{"status": "ok" | "more_data" | "failed", ...results}
```

- Integers are unsigned 64-bit.
- Paths are relative to the server root.
- An unknown `cmd` or a missing argument yields `failed`; the connection stays open.
- Results are present only with `ok` and `more_data`.

### Commands

| `cmd`   | Arguments                    | Request payload | Results                          | Response payload |
|---------|------------------------------|-----------------|----------------------------------|------------------|
| `ls`    | `path`                       | -               | `entries`                        | -                |
| `show`  | `path`, `offset` (default 0) | -               | -                                | File bytes       |
| `write` | `path`                       | Bytes to append | -                                | -                |
| `stat`  | `path`                       | -               | `type`, `size`, `mtime`          | -                |
| `mkdir` | `path`                       | -               | -                                | -                |
| `mv`    | `src`, `dst`                 | -               | -                                | -                |
| `rm`    | `path`                       | -               | -                                | -                |
| `df`    | -                            | -               | `capacity`, `free`, `available`  | -                |
| `du`    | `path`                       | -               | `size`                           | -                |

- `entries`: array of `{"name": string, "type": "file" | "directory"}`.
- `type`: `"file"` or `"directory"`.
- `mtime`: seconds since the Unix epoch.
- `show`: `more_data` means the file continues; request again with
  `offset` increased by the received `payload_size`.


