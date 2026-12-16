// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: names the app, through MAGDA's edition hook (magda/daw/extensions/Extension.hpp).

#include <memory>

#include "extensions/Extension.hpp"

namespace disableton {

namespace {

class DisabletonExtension final : public magda::extensions::Extension {
  public:
    const char* id() const override {
        return "disableton";
    }

    std::optional<magda::extensions::Edition> edition() const override {
        magda::extensions::Edition edition;
        edition.productName = "Disableton";
        edition.licenseNotice =
            "Free software under the GNU GPL v3, built on MAGDA. Get the source code";
        edition.licenseUrl = juce::URL("https://github.com/MidasWall619/disableton");
        edition.version = "0.1.0";
        return edition;
    }
};

[[maybe_unused]] const bool registered =
    magda::extensions::registerExtension([]() -> std::unique_ptr<magda::extensions::Extension> {
        return std::make_unique<DisabletonExtension>();
    });

}  // namespace

}  // namespace disableton
