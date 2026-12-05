# Third-party dependencies

Direct application and development dependencies are pinned to the versions below. Transitive Python dependencies are resolved by pip; a hash-locked Python requirements export remains a P01 follow-up.

| Dependency | Pinned version | License | Purpose |
|---|---:|---|---|
| Python | 3.12.x | PSF-2.0 | Runtime |
| setuptools | 75.6.0 | MIT | Python packaging |
| jsonschema | 4.22.0 | MIT | Evidence validation |
| FastAPI | 0.115.0 | MIT | Optional local API reference |
| Uvicorn | 0.30.6 | BSD-3-Clause | Optional local API reference |
| python-multipart | 0.0.18 | Apache-2.0 | Optional multipart API uploads |
| pytest | 8.3.3 | MIT | Tests |
| Ruff | 0.8.0 | MIT | Lint |
| httpx | 0.27.2 | BSD-3-Clause | API tests |
| CMake | 3.20+ | BSD-3-Clause | C build |
| GCC / Clang | C11-capable | GPL-3.0-or-later / Apache-2.0 WITH LLVM-exception | C compiler |
| OpenJDK / Temurin | 21 | GPL-2.0-only WITH Classpath-exception-2.0 | Synthetic corpus compilation |
| React | 18.3.1 | MIT | Web UI |
| React DOM | 18.3.1 | MIT | Web UI renderer |
| TypeScript | 5.7.2 | Apache-2.0 | Frontend type checking |
| Vite | 6.0.1 | MIT | Frontend build |
| @vitejs/plugin-react | 4.3.4 | MIT | Vite React integration |
| ESLint | 9.15.0 | MIT | Frontend lint |
| typescript-eslint | 8.16.0 | MIT | TypeScript lint rules |
| @types/react | 18.3.12 | MIT | React types |
| @types/react-dom | 18.3.1 | MIT | React DOM types |
| pnpm | 9.15.0 | MIT | Frontend package manager |
| GitHub Actions checkout/setup actions | v4/v5 | MIT | CI toolchain |
| pnpm/action-setup | v4 | MIT | CI package manager setup |
| Gitleaks | 8.21.2 | MIT | Secret scanning in CI |

No third-party/customer binary samples are committed. Java corpus fixtures are authored in-repository and compiled during CI. Review dependency updates monthly and update this table with every direct dependency change.
