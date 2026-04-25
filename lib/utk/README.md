MicroTalk decoder from vgmstream r2168, commit
d9875b1fff307e4759dfb85e49e3d5e6fb196f7c, src/coding/libs/utkdec.{c,h}.
https://github.com/vgmstream/vgmstream

Based on Andrew D'Addesio's public-domain utkencode decoder; vgmstream changes
are covered by the accompanying permissive COPYING notice. Original source
attribution remains in utkdec.h.

Local changes: make the header self-contained with stddef.h; count attempted
reads beyond a supplied buffer and expose utk_get_bytes_overread. The adapter
uses this diagnostic to reject truncated data while allowing one-byte codec
lookahead. Arithmetic and codec tables are unchanged.
