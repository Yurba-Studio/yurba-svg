# Getting started

## A whole program

Reads an SVG file and writes it as a PNG of the given width; the height keeps the document's aspect ratio.

```cpp
#include <yurba/svg/svg.h>
#include <cstdio>
#include <cstdlib>
namespace svg = yurba::svg;

int main(int argc, char** argv)
{
    if(argc < 4) {
        std::fprintf(stderr, "usage: svg2png in.svg out.png width\n");
        return 2;
    }
    auto doc = svg::Document::loadFromFile(argv[1]);
    if(!doc) {
        std::fprintf(stderr, "can't load %s\n", argv[1]);
        return 1;
    }
    svg::Bitmap bitmap = doc->renderToBitmap(std::atoi(argv[3]), -1);
    if(bitmap.isNull() || !bitmap.writeToPng(argv[2])) {
        std::fprintf(stderr, "can't write %s\n", argv[2]);
        return 1;
    }
    return 0;
}
```

```cmake
add_subdirectory(path/to/YurbaSVG YurbaSVG)
add_executable(svg2png svg2png.cpp)
target_link_libraries(svg2png PRIVATE yurba-svg)
```

`renderToBitmap(width, height)` takes `-1` for a side that follows the other one; with both `-1` the bitmap has the
document's own size. The pixels are premultiplied ARGB; `convertToRGBA()` turns them into straight RGBA in place.

## Drawing a recording

A renderer with its own paths (Direct2D, Skia, a GPU tessellator) draws the document from `record()`. Coordinates
are the document's own: scale them by your target size over `width()` and `height()`.

```cpp
auto list = doc->record();
if(!list || list->unsupported) {
    // text, an image, a pattern, a mask or a filter: draw renderToBitmap() instead
}
for(const svg::record::Command& c : list->commands) {
    switch(c.type) {
    case svg::record::Command::Fill:     /* path from c.verbs and c.points, c.matrix, c.paint, c.rule */ break;
    case svg::record::Command::Stroke:   /* the same, plus c.width, c.cap, c.join, c.miter, c.dashes */ break;
    case svg::record::Command::ClipPath: /* intersect the clip with the path */ break;
    case svg::record::Command::ClipRect: /* intersect the clip with c.rect */ break;
    case svg::record::Command::Save:     /* push the clip */ break;
    case svg::record::Command::Restore:  /* pop it */ break;
    case svg::record::Command::Group:    /* draw *c.group into a layer, then the layer with c.opacity */ break;
    }
}
```

Next: [Building](02-building.md).
