# TraceZero API

Build and start the local development stack from the repository root:

```sh
docker compose up --build
```

The API health probe is available at `GET /health`. Dynamic execution remains disabled.

## API key gate

Local Compose defaults to `TRACEZERO_ENV=development`, where API routes remain
available without a key for local development. To exercise the API-key gate:

```sh
TRACEZERO_ENV=production TRACEZERO_API_KEY="$(python -c 'import secrets; print(secrets.token_urlsafe(32))')" docker compose up --build
```

When `TRACEZERO_API_KEY` is configured, send it in the
`X-TraceZero-API-Key` header for every route except `/health`. Production
mode without a configured key fails closed with HTTP 503. Missing or incorrect
keys return HTTP 401. Do not commit the key; provide it through a deployment
secret manager.

This is a single shared service key for an early deployment boundary. It is
**not** user authentication, role-based access control, session management,
or tenant isolation. Those remain required before multi-customer production
use. Never expose the shared key in browser-delivered frontend code.

The API container runs as UID/GID 10001 and has a health check. The parser is
not yet deployed as a separate isolated runner; uploaded files are processed
by the API service with request and archive size limits.
