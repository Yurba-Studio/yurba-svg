// The exit code is the number of failed checks.
#include <yurba/svg/svg.h>

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace yurba::svg;

static int failures = 0;

static void check(bool ok, const char* name)
{
	std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
	if(!ok) failures++;
}

// the colour of a document's first fill
static bool fills(const Document& document, float r, float g, float b, float a = 1)
{
	const auto list = document.record();
	for(const auto& c : list ? list->commands : std::vector<record::Command>{})
	{
		if(c.type != record::Command::Fill) continue;

		const float* color = c.paint->color;
		return std::abs(color[0] - r) + std::abs(color[1] - g) + std::abs(color[2] - b) + std::abs(color[3] - a) < 0.01f;
	}

	return false;
}

static void colors()
{
	struct Case
	{
			const char* text;
			float rgba[4];
	};

	constexpr Case cases[] = {{"#f00", {1, 0, 0, 1}},
	                          {"#00ff0080", {0, 1, 0, 0.502f}},
	                          {"rgb(0, 50%, 255)", {0, 0.502f, 1, 1}},
	                          {"rgba(255,0,0,.5)", {1, 0, 0, 0.5f}},
	                          {"hsl(120, 100%, 25%)", {0, 0.5f, 0, 1}},
	                          {"rgb(255 0 0 / 40%)", {1, 0, 0, 0.4f}},
	                          {"hsl(120 100% 25%)", {0, 0.5f, 0, 1}},
	                          {"light-dark(#f00, rgb(0, 0, 255))", {1, 0, 0, 1}},
	                          {"light-dark(#f00)", {0, 0, 0, 1}},
	                          {"RebeccaPurple", {0.4f, 0.2f, 0.6f, 1}},
	                          // wrong ones leave the black of the initial value
	                          {"#ff", {0, 0, 0, 1}},
	                          {"rgb(1, 2", {0, 0, 0, 1}},
	                          {"nocolor", {0, 0, 0, 1}}};

	for(const Case& c : cases)
	{
		const auto document = Document::loadFromData(
			std::string(R"(<svg xmlns="http://www.w3.org/2000/svg" width="9" height="9"><rect width="9" height="9" fill=")") + c.text +
			R"("/></svg>)");
		check(document && fills(*document, c.rgba[0], c.rgba[1], c.rgba[2], c.rgba[3]), c.text);
	}
}

static void paths()
{
	struct Case
	{
			const char* data;
			bool right;
			std::vector<uint8_t> verbs;
			std::vector<float> points;
	};

	const Case cases[] = {
		{"M1 2 3,4l1-1zm5 5H9v.5.5", true, {0, 1, 1, 3, 0, 1, 1, 1}, {1, 2, 3, 4, 4, 3, 6, 7, 9, 7, 9, 7.5f, 9, 8}},
		{"M0 0C0 1 1 2 2 2S4 3 4 4", true, {0, 2, 2}, {0, 0, 0, 1, 1, 2, 2, 2, 3, 2, 4, 3, 4, 4}},
		{"M0 0Q3 3 6 0T12 0", true, {0, 2, 2}, {0, 0, 2, 2, 4, 2, 6, 0, 8, -2, 10, -2, 12, 0}},
		{"M1 0A1 1 0 01 0 1", true, {0, 2}, {1, 0, 1, 0.5523f, 0.5523f, 1, 0, 1}},
		{"M0 0A0 5 0 0 1 3 3", true, {0, 1}, {0, 0, 3, 3}},
		// what is before a mistake stays
		{"M1 1L2 2L3", false, {0, 1}, {1, 1, 2, 2}},
		{"L1 1", false, {}, {}},
		{"M0 0h10zz M20 20h10z", true, {0, 1, 3, 0, 1, 3}, {0, 0, 10, 0, 20, 20, 30, 20}},
		{"M0 0h1z 5", false, {0, 1, 3}, {0, 0, 1, 0}},
	};

	for(const Case& c : cases)
	{
		std::vector<uint8_t> verbs;
		std::vector<float> points;
		const bool right = parsePath(c.data, verbs, points) == c.right && verbs == c.verbs && points.size() == c.points.size();

		bool near = right;
		for(size_t i = 0; near && i < points.size(); ++i)
			near = std::abs(points[i] - c.points[i]) < 0.001f;

		check(near, c.data);
	}
}

// what the commands of a document with a mask, a pattern, text and a filter hold, also after serialize() and parse()
static void recordings()
{
	auto doc = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
        <mask id="m"><rect width="50" height="50" fill="#fff"/></mask>
        <pattern id="p" width="10" height="20" patternUnits="userSpaceOnUse"><rect width="5" height="5"/></pattern>
        <filter id="f"><feOffset dx="4"/><feDropShadow stdDeviation="2"/></filter>
        <rect width="80" height="80" fill="url(#p)" mask="url(#m)"/><rect width="10" height="10" filter="url(#f)"/></svg>)svg");
	auto list = doc ? doc->record() : nullptr;
	if(!list) return check(false, "record effects");

	const std::string bytes = record::serialize(*list);
	for(const auto& l : {list, record::parse(bytes.data(), bytes.size(), 1000, 1000)})
	{
		bool mask = false;
		bool pattern = false;
		size_t steps = 0;
		for(const auto& c : l ? l->commands : std::vector<record::Command>{})
		{
			if(c.type != record::Command::Group) continue;

			for(const auto& g : c.group->commands)
			{
				mask = mask || (g.type == record::Command::ApplyMask && g.luminance && !g.group->commands.empty());
				pattern = pattern || (g.paint && g.paint->type == record::Paint::Pattern && g.paint->values[0] == 10 &&
				                      g.paint->values[1] == 20 && !g.paint->tile->commands.empty());
				if(g.type == record::Command::ApplyFilter) steps = g.filter->steps.size();
			}
		}

		check(mask && pattern && steps == 6, l == list ? "record effects" : "parse effects");
	}

	bool refused = true;
	for(size_t size = 0; size < bytes.size(); ++size)
		refused = refused && !record::parse(bytes.data(), size, 1000, 1000);

	check(refused, "parse refuses cut bytes");
	check(!record::parse(bytes.data(), bytes.size(), 2, 1000) && !record::parse(bytes.data(), bytes.size(), 1000, 4),
	      "parse keeps the limits");

	// no damaged byte may crash it
	for(size_t i = 0; i < bytes.size(); ++i)
	{
		std::string damaged = bytes;
		damaged[i] = static_cast<char>(damaged[i] ^ 0xff);
		record::parse(damaged.data(), damaged.size(), 1000, 1000);
	}
}

static std::unique_ptr<Document> loaded(const std::string& body)
{
	return Document::loadFromData(R"(<svg xmlns="http://www.w3.org/2000/svg" width="200" height="200">)" + body + "</svg>");
}

// the box of the element with the id "e" without its stroke
static Box boxOf(const std::string& body)
{
	const auto document = loaded(body);
	return document ? document->getElementById("e").getFillBoundingBox() : Box(-1, -1, -1, -1);
}

static void checkBox(const std::string& body, float x, float y, float w, float h, const char* name)
{
	const Box b = boxOf(body);
	const bool right = std::abs(b.x - x) + std::abs(b.y - y) + std::abs(b.w - w) + std::abs(b.h - h) < 0.01f;
	if(!right) std::printf("     %g %g %g %g\n", b.x, b.y, b.w, b.h);

	check(right, name);
}

static void boxes()
{
	checkBox(R"(<line id="e" x1="100" y1="50" x2="0" y2="10"/>)", 0, 10, 100, 40, "box: line to the left and up");
	checkBox(R"(<path id="e" d="M0 0C0 100 100 100 100 0"/>)", 0, 0, 100, 75, "box: curve");
	checkBox(R"(<path id="e" d="M0 0Q50 100 100 0"/>)", 0, 0, 100, 50, "box: quadratic curve");
	checkBox(R"(<path id="e" d="M0 0C10 10 20 20 30 30"/>)", 0, 0, 30, 30, "box: straight curve");
	checkBox(R"(<g id="e"><g/><style/><path d=""/><rect x="100" y="100" width="10" height="20"/></g>)", 100, 100, 10, 20,
	         "box: children without geometry");
	checkBox(R"(<g id="e"><g/></g>)", 0, 0, 0, 0, "box: empty group");
	checkBox(R"(<rect id="e" width="1em" height="2em"/>)", 0, 0, 16, 32, "box: default font size");

	const auto width = [](const char* text)
	{
		return boxOf(text).w;
	};

	check(std::abs(width(R"(<text id="e">a<!-- hidden -->b</text>)") - width(R"(<text id="e">ab</text>)")) < 1, "text: no comments");
	check(width(R"(<text id="e">ab</text>)") == width(R"(<text id="e" font-size="16">ab</text>)"), "text: default font size");
	check(std::abs(boxOf(R"(<text id="e" x=" 10 20">A</text>)").x - 10) < 0.01f, "text: space before a list");

	const Box letters = boxOf(R"(<text id="e" x="10 50 90" text-anchor="middle">AAA</text>)");
	check(std::abs(letters.x + letters.w / 2 - 50) < 0.5f, "text: each x starts a chunk");
}

static void sheets()
{
	// each makes the rectangle red
	constexpr const char* cases[] = {
		".a{} .b{fill:#f00}",
		".b:nth-child(2n){fill:#0f0} .b{fill:#f00}",
		".b::before{fill:#0f0} .b{fill:#f00}",
		".b{*zoom:1;fill:#f00}",
		".b{fill:#f00",
		"} .a{} .b{fill:#f00}",
		"@import url(x?a;b); .b{fill:#f00}",
		"@media print{.b{fill:#0f0}} .b{fill:#f00}",
		":is(.a,.b){fill:#f00}",
		":not(.a .b){fill:#f00}",
		"rect:only-of-type{fill:#f00}",
		".\xc3\xa9{fill:#f00}",
		".\\31 x{fill:#f00}",
		".b{fill:#f00} /* .b{fill:#0f0}",
		"/*<![CDATA[*/ .b{fill:#f00} /*]]>*/",
		".b{fill:#f00}<!-- .b{fill:#0f0} -->",
	};

	for(const char* text : cases)
	{
		const auto document = loaded(std::string("<style>") + text + "</style><rect class=\"b 1x \xc3\xa9\" width=\"9\" height=\"9\"/>");
		check(document && fills(*document, 1, 0, 0), text);
	}

	constexpr const char* attributes[] = {
		R"(color="#f00" fill="currentColor")",      R"(fill="currentColor" color="#f00")", R"(style="color:#f00;fill:currentColor")",
		R"(style=";*zoom:1;fill:#f00 !important")", R"(style="fill:#f00;stroke/*")",       R"(style="fill:#f00; /*")",
	};

	for(const char* text : attributes)
	{
		const auto document = loaded(std::string("<rect width=\"9\" height=\"9\" ") + text + "/>");
		check(document && fills(*document, 1, 0, 0), text);
	}
}

static void selectors()
{
	const auto red = [](const char* selector, const std::string& body)
	{
		const auto document = loaded("<style>" + std::string(selector) + " { fill: #ff0000 }</style>" + body);
		check(document && fills(*document, 1, 0, 0), selector);
	};

	// the nearest candidate is not the one that matches
	const std::string rect = R"(<rect width="10" height="10"/>)";
	red(".a &gt; .b rect", R"(<g class="a"><g class="b"><g><g class="b">)" + rect + "</g></g></g></g>");
	red(".a + .b ~ rect", R"(<g class="a"/><g class="b"/><g class="b"/>)" + rect);

	const auto collapsed = loaded(R"(<rect visibility="collapse" width="10" height="10"/>)");
	check(collapsed && !collapsed->elementFromPoint(5, 5), "collapse: no hit");

	const auto huge = loaded(R"(<rect width="1e99999999999" height="10"/><rect width="10" height="1e-99999999999"/>)");
	check(huge != nullptr, "a huge exponent");
}

static size_t countOf(const std::shared_ptr<const record::List>& list, record::Command::Type type)
{
	size_t count = 0;
	for(const auto& c : list ? list->commands : std::vector<record::Command>{})
		count += c.type == type;

	return count;
}

static void references()
{
	const auto nested = loaded(R"(<defs><circle id="c" r="5"/><g id="g"><use href="#c"/></g></defs><use href="#g"/>)");
	check(nested && countOf(nested->record(), record::Command::Fill) == 1, "use of a group with a use");

	const auto marked = loaded(R"svg(<marker id="m" markerWidth="4" markerHeight="4"><rect width="2" height="2"/></marker>
        <path d="M10 10h10v10zh-5v-5z" marker-end="url(#m)"/>)svg");
	const auto list = marked ? marked->record() : nullptr;
	const record::Command* last = nullptr;

	for(const auto& c : list ? list->commands : std::vector<record::Command>{})
	{
		if(c.type == record::Command::Fill) last = &c;
	}

	check(last && last->matrix[4] == 10 && last->matrix[5] == 10, "marker after two closes");

	const auto image = loaded(
		R"svg(<image width="9" height="9" href="data:image/png;base64,%69VBORw0KGgoAAAANSUhEUgAAAAIAAAACCAIAAAD91Jpz%0AAAAAFklEQV)svg"
		R"svg(R4nGO4w6DBsMCGQc7mxK8TDAAd8ATFuy6sGQAAAABJRU5ErkJggg%3D%3D"/>)svg");
	check(image && countOf(image->record(), record::Command::DrawImage) == 1, "percent-encoded image");

	// what another process reads has no infinite numbers
	const std::string rect = R"(<rect width="9" height="9" )";
	const std::string finite[] = {
		R"(<pattern id="p" viewBox="0 0 0 0" width="1" height="1"><rect width="1" height="1"/></pattern>)" + rect +
			R"svg(fill="url(#p)"/>)svg",
		R"(<filter id="f"><feMorphology radius="1e39"/></filter>)" + rect + R"svg(filter="url(#f)"/>)svg",
	};

	for(const std::string& text : finite)
	{
		const auto document = loaded(text);
		const auto recorded = document ? document->record() : nullptr;
		const std::string bytes = recorded ? record::serialize(*recorded) : std::string();
		check(record::parse(bytes.data(), bytes.size(), 1000, 1000) != nullptr, text.c_str());
	}
}

static std::string repeated(const char* text, int count)
{
	std::string out;
	for(int i = 0; i < count; ++i)
		out += text;

	return out;
}

// files that ask for endless work or for more stack than a thread has
static void hostile()
{
	const std::string rect = R"(<rect width="9" height="9" fill="#f00"/>)";
	constexpr int kDeep = 20000;

	auto document = loaded(repeated("<g>", kDeep) + rect + repeated("</g>", kDeep) + rect);
	check(document && fills(*document, 1, 0, 0), "deep groups");

	document = loaded("<style>" + repeated(":not(", kDeep) + repeated(")", kDeep) + "{} rect{fill:#f00}</style>" + rect);
	check(document && fills(*document, 1, 0, 0), "deep :not()");

	std::string uses;
	std::string patterns;
	std::string masks;

	for(int i = 0; i < 30; ++i)
	{
		const std::string id = std::to_string(i);
		const std::string next = std::to_string(i + 1);
		const std::string use = "<use href=\"#u" + next + "\"/>";
		uses += "<g id=\"u" + id + "\">" + use + use + "</g>";

		const std::string filled = "<rect width=\"9\" height=\"9\" fill=\"url(#p" + next + ")\"/>";
		patterns += "<pattern id=\"p" + id + "\" width=\"1\" height=\"1\">" + filled + filled + "</pattern>";
	}

	for(int i = 0; i < 5000; ++i)
		masks += "<mask id=\"m" + std::to_string(i) + "\" mask=\"url(#m" + std::to_string(i + 1) + ")\">" + rect + "</mask>";

	document = loaded("<defs>" + uses + "<g id=\"u30\">" + rect + "</g></defs><use href=\"#u0\"/>");
	check(document && document->record(), "uses that double at each level");

	document = loaded(patterns + "<pattern id=\"p30\" width=\"1\" height=\"1\">" + rect +
	                  "</pattern><rect width=\"9\" height=\"9\" fill=\"url(#p0)\"/>");
	check(document && document->record(), "patterns that double at each level");

	document = loaded(masks + "<rect width=\"9\" height=\"9\" mask=\"url(#m0)\"/>");
	check(document && document->record(), "a chain of masks");
}

int main()
{
	const char* square = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10">
        <rect id="r" x="10" width="10" height="10" fill="#ff0000"/></svg>)svg";

	auto doc = Document::loadFromData(square);
	check(doc && doc->width() == 20 && doc->height() == 10, "load");
	if(doc)
	{
		auto list = doc->record();
		int fills = 0;
		bool red = false;

		for(const auto& c : list ? list->commands : std::vector<record::Command>{})
		{
			if(c.type != record::Command::Fill) continue;

			fills++;
			red = c.paint && c.paint->color[0] == 1.f && c.paint->color[1] == 0.f;
		}

		check(list && fills == 1 && red, "record");

		check(doc->elementFromPoint(15, 5).getAttribute("id") == "r", "hit inside");
		check(!doc->elementFromPoint(5, 5), "hit outside");
		check(doc->getElementById("r").sourceOffset() > 0, "source offset");
	}

	// a circle: the corner of its box is outside the shape
	auto circle = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10">
        <circle cx="5" cy="5" r="5"/></svg>)svg");
	check(circle && !circle->elementFromPoint(0.5f, 0.5f) && circle->elementFromPoint(5, 5), "hit by outline");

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
		check(fills(*built, 0, 1, 0), "build: sheet beats presentation attribute");
	}

	auto foreign = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
        <foreignObject id="f" x="10" y="20" width="30" height="40"/></svg>)svg");
	Box box;
	check(foreign && foreign->getElementById("f").foreignObjectBox(box) && box.x == 10 && box.y == 20 && box.w == 30 && box.h == 40,
	      "foreignObject box");

	auto blurred = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10">
        <filter id="b"><feGaussianBlur stdDeviation="2 3"/></filter><rect id="r" filter="url(#b)" width="5" height="5"/></svg>)svg");
	float bx = 0;
	float by = 0;
	check(blurred && blurred->getElementById("r").filter(bx, by) == Element::Filter::Blur && bx == 2 && by == 3, "filter");

	colors();
	paths();
	recordings();
	boxes();
	sheets();
	selectors();
	references();
	hostile();

	std::printf("%s\n", failures ? "failed" : "all passed");
	return failures;
}
