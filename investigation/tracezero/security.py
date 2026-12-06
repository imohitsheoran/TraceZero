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
