// Draws a display.json to an image using the real firmware layout code.
//   render snow|fishing|settings report.json out.pbm [unix-time]
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "layout.h"
#include "parse.h"

int main(int argc, char** argv) {
  if (argc < 4) {
    std::cerr << "usage: render snow|fishing|settings report.json out.pbm [unix-time]\n";
    return 2;
  }
  setenv("TZ", "MST7MDT,M3.2.0,M11.1.0", 1);
  tzset();
  const std::string mode = argv[1];
  GFXcanvas1 canvas(core::kWidth, core::kHeight);
  if (mode == "settings") {
    core::SeasonEditor editor{core::Seasons{}};
    editor.next();
    core::drawSettings(canvas, editor);
  } else {
    std::ifstream in(argv[2]);
    const std::string json((std::istreambuf_iterator<char>(in)), {});
    core::Report report;
    if (const char* error = core::parseReport(json.data(), json.size(), report)) {
      std::cerr << error << "\n";
      return 1;
    }
    const time_t now = argc > 4 ? atoll(argv[4]) : report.generated_at + 600;
    core::drawReport(canvas, report, mode == "snow" ? core::Mode::Snow : core::Mode::Fishing, now);
  }
  std::ofstream out(argv[3], std::ios::binary);
  out << "P4\n" << core::kWidth << " " << core::kHeight << "\n";
  // PBM uses 1 = black; the canvas uses 1 = white.
  for (int i = 0; i < core::kWidth / 8 * core::kHeight; i++)
    out.put(static_cast<char>(~canvas.getBuffer()[i]));
}
