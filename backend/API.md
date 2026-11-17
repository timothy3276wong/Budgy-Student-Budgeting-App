# Backend API

The shared authenticated service is at `https://ttinker.net/budgy-debug/`.
See [the exact contract](web/openapi.json) and [the live reference](https://ttinker.net/budgy-debug/api-docs).
Qt pages should use [ApiClient](../frontend-qt/Budgy/network/ApiClient.h); see
[quick setup](../MIDDLEWARE_QUICKSTART.md). The old global transaction/category
handlers are retained as historical source but are not registered by the active
server. Category IDs come from the signed-in account, not fixed IDs 1–5.

Build/deploy instructions: [backend README](README.md).
