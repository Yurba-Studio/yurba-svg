// svg_test: each check prints its name; the exit code is the number of failures.
#include <yurba/svg/svg.h>

#include <cstdio>
#include <cstring>

using namespace yurba::svg;

static int failures = 0;

static void check(bool ok, const char* name)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    if(!ok) failures++;
}

static uint32_t pixel(const Bitmap& bitmap, int x, int y)
{
    uint32_t v;
    std::memcpy(&v, bitmap.data() + y * bitmap.stride() + x * 4, 4);
    return v;
}

int main()
{
    const char* square = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10">
        <rect id="r" x="10" width="10" height="10" fill="#ff0000"/></svg>)svg";
    auto doc = Document::loadFromData(square);
    check(doc && doc->width() == 20 && doc->height() == 10, "load");
    if(doc)
    {
        Bitmap bitmap = doc->renderToBitmap();
        check(bitmap.width() == 20 && pixel(bitmap, 15, 5) == 0xffff0000 && pixel(bitmap, 5, 5) == 0, "render");

        auto list = doc->record();
        int fills = 0;
        bool red = false;
        for(const auto& c : list ? list->commands : std::vector<record::Command>{}) {
            if(c.type != record::Command::Fill) continue;
            fills++;
            red = c.paint && c.paint->color[0] == 1.f && c.paint->color[1] == 0.f;
        }
        check(list && !list->unsupported && fills == 1 && red, "record");

        check(doc->elementFromPoint(15, 5).getAttribute("id") == "r", "hit inside");
        check(!doc->elementFromPoint(5, 5), "hit outside");
        check(doc->getElementById("r").sourceOffset() > 0, "source offset");
    }

    // a circle: the corner of its box is outside the shape
    auto circle = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10">
        <circle cx="5" cy="5" r="5"/></svg>)svg");
    check(circle && !circle->elementFromPoint(0.5f, 0.5f) && circle->elementFromPoint(5, 5), "hit by outline");

    // a document built from elements
    auto built = Document::create();
    {
        Element root = built->documentElement();
        root.setMarkupAttribute("width", "10");
        root.setMarkupAttribute("height", "10");
        Element style = root.appendChild("style");
        style.appendText("rect { fill: #00ff00 }");
        Element rect = root.appendChild("rect");
        rect.setMarkupAttribute("width", "10");
        rect.setMarkupAttribute("height", "10");
        rect.setMarkupAttribute("fill", "#0000ff");
        check(!root.appendChild("no-such-tag"), "unknown tag");
        built->finishBuild();
        Bitmap bitmap = built->renderToBitmap();
        check(bitmap.width() == 10 && pixel(bitmap, 5, 5) == 0xff00ff00, "build: sheet beats presentation attribute");
    }

    auto foreign = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
        <foreignObject id="f" x="10" y="20" width="30" height="40"/></svg>)svg");
    Box box;
    check(foreign && foreign->getElementById("f").foreignObjectBox(box) && box.x == 10 && box.y == 20 && box.w == 30
              && box.h == 40,
          "foreignObject box");

    auto blurred = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10">
        <filter id="b"><feGaussianBlur stdDeviation="2 3"/></filter><rect id="r" filter="url(#b)" width="5" height="5"/></svg>)svg");
    float bx = 0, by = 0;
    check(blurred && blurred->getElementById("r").filter(bx, by) == Element::Filter::Blur && bx == 2 && by == 3, "filter");

    std::printf("%s\n", failures ? "failed" : "all passed");
    return failures;
}
