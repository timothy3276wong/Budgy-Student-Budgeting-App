# Weekly update — November 20, 2026

I integrated the team's Student Hub and Friends & Debts pages with our shared C++
backend, added account-specific storage and conflicting-save protection, and merged
the server integration into main while preserving the newer Transactions UI.

I then integrated Yash's Budget Wrapped page and Timothy's backend connection.
I fixed stale account data during switching/loading/errors, added delayed-response
and session-expiry checks, and deployed the updated server. Everyone can use main
with the same ApiClient and existing server.

Validation: 8 backend suites, 197 HTTP checks across 36 API operations, client
fixtures and actual Qt workflows passed. The main remaining check is running the
complete app on a teammate's Windows machine and rehearsing the group demo.
Wrapped uses last month until the final day of this month; prepare fictional
expenses in the matching month when rehearsing.

Source contributions: Yash authored the Wrapped UI; Timothy authored its monthly
query/API connection. Breun handled shared-server integration, account-state fixes,
validation and deployment. No Windows runtime validation is claimed.
