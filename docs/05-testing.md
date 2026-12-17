# Testing

Build the `x64-release` preset (see [Building](02-building.md)), then run:

```
dist\x64-release\svg_test.exe
```

Each check prints `ok` or `FAIL`; the exit code is the number of failures. It checks:

- loading a document and its intrinsic size;
- rendering: a pixel inside and outside a shape;
- recording: one fill command with its colour;
- hit testing: inside and outside a rectangle, and a circle's corner outside its outline;
- `sourceOffset`;
- building from elements: an unknown tag gives a null element, a style sheet overrides a presentation attribute;
- `foreignObjectBox`;
- `filter`: a single blur with two deviations.
