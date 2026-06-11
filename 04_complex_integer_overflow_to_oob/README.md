# 04_complex_integer_overflow_to_oob

More complicated static-analysis case. A packet count is decoded from bytes, multiplied into an allocation size with a 32-bit integer, and later used as the loop bound for writes and reads.

Expected policy/CWE match: `CWE-190` integer overflow/wraparound leading to `CWE-787` out-of-bounds write and possible `CWE-125` out-of-bounds read.
