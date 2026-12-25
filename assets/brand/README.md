# Brand assets — TsuruPDF · Blood

Marks for the Blood rewrite of TsuruPDF. Both keep the original TsuruPDF artwork recognizable and add blood-red ink plus the language name **Blood**.

| File | Size | Source | Changes |
| --- | --- | --- | --- |
| `tsuru-blood-horizontal.png` | 3040×1024 PNG | `public/tsuru-horizontal-pdf.png` from the Rust TsuruPDF repository | Placed on the app icon's dark navy (`#0d1927`); `· Blood` added after the `TSURU PDF` wordmark in crimson serif (`#b01010`); blood drips hanging from the crane's body and from the `PDF` badge; small splatter droplets |
| `tsuru-blood-icon-1024.png` | 1024×1024 PNG | `public/tsuru-app-icon-1024.png` from the Rust TsuruPDF repository | Crimson `Blood` pill at the top; blood drips from the crane's body and from the red sun / blue wing; small splatter droplets on the mountains |
| `tsuru-blood-icon.ico` | 16–256 px ICO | `tsuru-blood-icon-1024.png` | Downscaled with Pillow for the Windows executable, installer and Start Menu shortcut |

The original crane, palette, wordmark, PDF badge, mountains, river and wave pattern are preserved. The images were composed programmatically with Pillow at 2× supersampling from the original PNGs; the image-generation model was unavailable (empty balance), so no generative redraw was used. The wordmark `Blood` is set in New York (Apple serif) to match the original `TSURU` serif, and the crimson matches the original `PDF` badge (`#b01010`).
