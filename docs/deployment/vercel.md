# Static deployment — Vercel

TraceZero Phase 1 is browser-first. Deploy only the static frontend; do not
deploy the optional FastAPI reference service, PostgreSQL, Redis, or any
binary-processing worker for this MVP.

## Vercel project settings

1. Import the GitHub repository `imohitsheoran/TraceZero`.
2. Set **Root Directory** to `frontend`.
3. Framework preset: **Vite**.
4. Build command: `pnpm build`.
5. Output directory: `dist`.
6. Install command: `pnpm install --no-frozen-lockfile`.
7. Production branch: `main` only after the reviewed deployment commit is merged.
8. Keep preview deployments enabled for the feature branch.

The `frontend/vercel.json` file supplies SPA fallback routing and baseline
browser security headers. The project is static: no API URL, API key, database
credential, or other secret belongs in Vite client environment variables.

## Before production promotion

- Confirm GitHub Actions is green for the exact commit being deployed.
- Test the preview URL on desktop and mobile.
- Verify refresh/deep-link fallback returns the SPA.
- Verify DevTools Network shows no customer binary upload or unexpected
  third-party requests.
- Verify local IndexedDB investigation history survives a reload.
- Verify export/download and import/restore behavior with test artifacts.
- Confirm the deployment uses HTTPS and the security headers are present.
- Keep dynamic execution disabled; do not upload real customer artifacts to
  test deployments.

## Important product boundary

The hosted site serves static application assets only. Investigation data and
customer binaries remain in the user's browser. Browser storage is local to
that browser/profile and is not a cloud backup or multi-device sync. The
optional API is not production-ready for multi-tenant customer data.

## Rollback

Use the hosting provider's previous successful deployment rollback. Do not
force-push or rewrite Git history to roll back a hosted static release.
