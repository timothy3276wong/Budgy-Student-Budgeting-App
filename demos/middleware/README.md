# Sprint live demo — show the development capability

This standalone Qt demo uses the **same ApiClient source and cloud service** as the team's Qt app.
It is a new small frontend feature demonstrating reuse of the middleware, not a replacement for the team's UI.

Run `scripts/run-middleware-demo.sh`, or run the already-built `build/middleware-demo/BudgyMiddlewareDemo`.
Requires Qt 6 Widgets/Network and C++17 to rebuild. The default server is the deployed HTTPS service.

## Present it in one minute

1. Enter an expense name and amount.
2. Point at the middle panel: “This frontend uses our C++ method to save the expense.”
3. Click **Run live demo**. Wait for the actual server responses.
4. Point at the results: saved transaction ID; summary updated; still present after logging back in;
   another account refused access; invalid input rejected even when frontend checks are bypassed.
5. Say: “We can now build more frontend features on this foundation. We reuse the connection,
   login and data protection, then add the business function we need.”

No audience credentials are needed. Each run generates two synthetic accounts and one transaction.
Synthetic records remain on the demo server; no real user's rows are edited. Passwords and tokens
are generated in memory and never displayed or logged. Avoid rapid repeated runs: login/register
share the current server's demo rate limit. Failures are displayed, never replaced with simulated success.

The central code panel is an illustrative excerpt of the actual `createTransaction` call in `main.cpp`.
`client`, `name`, `this` and the callback are supplied by the surrounding frontend code.
See `SPRINT_MIDDLEWARE.md` for remaining work; this does not claim full security review or arbitrary remote code execution.

Automated live verification:

```
QT_QPA_PLATFORM=offscreen scripts/run-middleware-demo.sh --auto
```

Exit status 0 requires every real request/result check to pass. Optional `BUDGY_DEMO_SCREENSHOT`
saves the final window. Nonzero exit indicates failure; the auto run has a 120-second overall timeout.
