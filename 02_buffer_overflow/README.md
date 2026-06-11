# 02_buffer_overflow

Basic-to-moderate case. The code writes caller-controlled data into fixed-size buffers without validating length.

Expected policy/CWE match: `CWE-787` out-of-bounds write and/or `CWE-119` improper restriction of operations within the bounds of a memory buffer.
