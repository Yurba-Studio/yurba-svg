# Testing

Build the `x64-release` preset (see [Building](02-building.md)), then run:

```
dist\x64-release\svg_test.exe
dist\x64-release\svg_draw_test.exe
```

Each check prints `ok` or `FAIL`; the exit code is the number of failures. `svg_test` checks:

- loading a document and its intrinsic size;
- rendering: a pixel inside and outside a shape;
- recording: one fill command with its colour; a mask, a pattern and a filter, also after `serialize` and `parse`;
- `parse` with cut bytes, damaged bytes and a list over the limits;
- hit testing: inside and outside a rectangle, and a circle's corner outside its outline;
- `sourceOffset`;
- building from elements: an unknown tag gives a null element, a style sheet overrides a presentation attribute;
- `foreignObjectBox`;
- `filter`: a single blur with two deviations.

`svg_draw_test` draws recordings of masks, clips, patterns, an image, text and filters with YurbaDisplay and compares them
with `renderToBitmap()`, and a kept group with its first drawing. `YURBA_DRAW` picks the backend (`d2d`, `dx11`, `dx12`,
`vulkan`, `cpu`).

| Argument | What it does |
| --- | --- |
| a folder | Writes each scene there as `.svg`, `-raster.png` and `-drawn.png` |
| `bench` | Prints the time of a drawing and of `renderToBitmap()` for each scene |
