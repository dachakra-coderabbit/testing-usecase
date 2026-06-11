# 03_use_after_free

Moderate case. The free occurs in a helper, and the dangling pointer is consumed by the caller.

Expected policy/CWE match: `CWE-416` use after free.
