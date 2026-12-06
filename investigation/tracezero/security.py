"""Default-deny response headers for the TraceZero API.

This middleware does not provide authentication or tenant isolation. It is one
layer of the API's browser-facing defense-in-depth controls.
"""

from __future__ import annotations


class SecurityHeadersMiddleware:
    def __init__(self, app):
        self.app = app

    async def __call__(self, scope, receive, send):
        if scope.get("type") != "http":
            await self.app(scope, receive, send)
            return

        async def send_with_security_headers(message):
            if message.get("type") == "http.response.start":
                headers = {
                    key.lower(): (key, value)
                    for key, value in message.get("headers", [])
                }
                defaults = {
                    b"x-content-type-options": b"nosniff",
                    b"x-frame-options": b"DENY",
                    b"referrer-policy": b"no-referrer",
                    b"permissions-policy": b"camera=(), microphone=(), geolocation=()",
                    b"cross-origin-resource-policy": b"same-origin",
                    b"cache-control": b"no-store",
                    b"content-security-policy": (
                        b"default-src 'none'; base-uri 'none'; "
                        b"frame-ancestors 'none'; form-action 'none'"
                    ),
                }
                for key, value in defaults.items():
                    headers.setdefault(key, (key, value))
                message["headers"] = list(headers.values())
            await send(message)

        await self.app(scope, receive, send_with_security_headers)


class ApiKeyMiddleware:
    """Optional single-service API key gate; not a substitute for tenant auth.

    Local development remains usable without a key. Production refuses to
    serve API routes until a key is configured. /health stays public for probes.
    """

    def __init__(self, app):
        self.app = app

    async def __call__(self, scope, receive, send):
        if scope.get("type") != "http":
            await self.app(scope, receive, send)
            return

        from hmac import compare_digest
        from os import environ

        path = scope.get("path", "")
        if path == "/health":
            await self.app(scope, receive, send)
            return

        configured_key = environ.get("TRACEZERO_API_KEY", "")
        environment = environ.get("TRACEZERO_ENV", "development").lower()
        supplied_key = next(
            (
                value.decode("latin-1")
                for name, value in scope.get("headers", [])
                if name.lower() == b"x-tracezero-api-key"
            ),
            "",
        )

        status = None
        detail = b""
        if not configured_key and environment == "production":
            status, detail = 503, b'{"detail":"API authentication is not configured"}'
        elif configured_key and not compare_digest(supplied_key, configured_key):
            status, detail = 401, b'{"detail":"invalid or missing API key"}'

        if status is None:
            await self.app(scope, receive, send)
            return

        await send({
            "type": "http.response.start",
            "status": status,
            "headers": [
                (b"content-type", b"application/json"),
                (b"content-length", str(len(detail)).encode("ascii")),
                (b"www-authenticate", b"ApiKey") if status == 401 else (b"cache-control", b"no-store"),
            ],
        })
        await send({"type": "http.response.body", "body": detail})
