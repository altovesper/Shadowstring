# Deploy

Shadowstring is a static site: the landing page plus the WebAssembly build in `play/`, served at https://shadowstring.scripta.web.id.

The server is the SCRIPTA home box (Arch Linux) behind a Cloudflare Tunnel. Caddy listens on
`127.0.0.1:80` with one `http://:80` site; every demo host is a `handle` block in
`/etc/caddy/scripta-demos.caddy`, imported once into that site. The tunnel route for
`shadowstring.scripta.web.id` points at `http://localhost:80`.

## Layout on the server

| Path | What |
|---|---|
| `/data/sites/shadowstring` | Landing page (`site/`) with the Emscripten build copied into `play/`, served by Caddy as static files |

## One-time setup

As root, add `deploy/Caddyfile.shadowstring` to `/etc/caddy/scripta-demos.caddy`, then `caddy validate`
and `systemctl reload caddy`.

## Update

```bash
bash deploy/deploy.sh
```

`deploy.sh` expects the Emscripten SDK on `PATH` (see `site/README.md`). `site/tools` and `site/README.md` are left out of the upload.
