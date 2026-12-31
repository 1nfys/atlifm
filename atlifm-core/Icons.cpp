#include "Icons.hpp"
#include "../atlifm-theme/Theme.hpp"
#include <algorithm>
#include <QFile>
#include <QHash>
#include <QTextStream>

namespace Icons {

struct CustomIconEntry {
    QString glyph;
    QColor color;
};

struct CustomIconsMap {
    bool loaded{false};
    QHash<QString, CustomIconEntry> dirs;
    QHash<QString, CustomIconEntry> files;
    QHash<QString, CustomIconEntry> exts;
};

static CustomIconsMap& customIconsState() {
    static CustomIconsMap s_state;
    return s_state;
}

static void loadCustomIconsIfNeeded() {
    auto& state = customIconsState();
    if (state.loaded) return;
    state.loaded = true;
    state.dirs.clear();
    state.files.clear();
    state.exts.clear();

    const QString dir = Theme::configDir();
    if (dir.isEmpty()) return;
    QFile file(dir + QStringLiteral("/icons.conf"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        const QString lhs = line.left(eq).trimmed();
        const int colon = lhs.indexOf(QLatin1Char(':'));
        if (colon <= 0) continue;
        const QString scope = lhs.left(colon).trimmed().toLower();
        const QString key = lhs.mid(colon + 1).trimmed();
        if (key.isEmpty()) continue;

        const QString rhs = line.mid(eq + 1).trimmed();
        if (rhs.isEmpty()) continue;
        const QStringList parts = rhs.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        CustomIconEntry entry;
        entry.glyph = parts.first();
        if (parts.size() >= 2) {
            const QColor c(parts[1]);
            if (c.isValid()) entry.color = c;
        }
        if (scope == QLatin1String("dir")) {
            state.dirs.insert(key, entry);
        } else if (scope == QLatin1String("file")) {
            state.files.insert(key, entry);
        } else if (scope == QLatin1String("ext")) {
            state.exts.insert(key.toLower(), entry);
        }
    }
}

static bool applyCustomIcon(const QHash<QString, CustomIconEntry>& map,
                            const QString& key, const QColor& fallbackColor,
                            IconInfo& out) {
    const auto it = map.constFind(key);
    if (it == map.constEnd()) return false;
    out.glyph = it->glyph;
    out.color = it->color.isValid() ? it->color : fallbackColor;
    return true;
}

void reloadCustomIcons() {
    customIconsState().loaded = false;
    loadCustomIconsIfNeeded();
}

QString resolveBookmarkGlyph(const QString& title,
                             const std::filesystem::path& path,
                             const QString& fallbackGlyph) {
    loadCustomIconsIfNeeded();
    const auto& dirs = customIconsState().dirs;
    const auto find = [&](const QString& key) -> QString {
        const auto it = dirs.constFind(key);
        return it != dirs.constEnd() ? it->glyph : QString();
    };
    if (!title.isEmpty()) {
        if (QString g = find(title); !g.isEmpty()) return g;
        if (QString g = find(title.toLower()); !g.isEmpty()) return g;
    }
    if (!path.empty()) {
        const QString fname = QString::fromUtf8(path.filename().c_str());
        if (!fname.isEmpty()) {
            if (QString g = find(fname); !g.isEmpty()) return g;
            if (QString g = find(fname.toLower()); !g.isEmpty()) return g;
        }
    }
    if (fallbackGlyph == QStringLiteral("\uf0a0")) {
        if (QString g = find(QStringLiteral("drive")); !g.isEmpty()) return g;
    }
    return fallbackGlyph;
}

struct PresetIcon {
    const char* glyph;
    const char* colorHex;
};

// глушим пресетные цвета чтобы значки не спорили с темой
inline QColor mutedPresetColor(const QColor& c) {
    if (!c.isValid()) return c;
    float h = 0.0f, s = 0.0f, l = 0.0f;
    c.getHslF(&h, &s, &l);
    if (s <= 0.0f) return c; // серые цвета не трогаем
    return QColor::fromHslF(h, static_cast<float>(s * 0.65), l);
}


inline const std::unordered_map<std::string_view, PresetIcon>& getPresetDirs() {
    static const std::unordered_map<std::string_view, PresetIcon> s_dirs = {
        {".config", PresetIcon{"", "#ff9800"}},
        {".git", PresetIcon{"", "#009688"}},
        {".github", PresetIcon{"", "#03a9f4"}},
        {".npm", PresetIcon{"", "#03a9f4"}},
        {"Desktop", PresetIcon{"", "#009688"}},
        {"Development", PresetIcon{"", "#009688"}},
        {"Documents", PresetIcon{"", "#009688"}},
        {"Downloads", PresetIcon{"", "#009688"}},
        {"Library", PresetIcon{"", "#009688"}},
        {"Movies", PresetIcon{"", "#009688"}},
        {"Music", PresetIcon{"", "#009688"}},
        {"Pictures", PresetIcon{"", "#009688"}},
        {"Public", PresetIcon{"", "#009688"}},
        {"Videos", PresetIcon{"", "#009688"}},
    };
    return s_dirs;
}

inline const std::unordered_map<std::string_view, PresetIcon>& getPresetFiles() {
    static const std::unordered_map<std::string_view, PresetIcon> s_files = {
        {".babelrc", PresetIcon{"", "#666620"}},
        {".bash_profile", PresetIcon{"", "#447028"}},
        {".bashrc", PresetIcon{"", "#447028"}},
        {".clang-format", PresetIcon{"", "#526064"}},
        {".clang-tidy", PresetIcon{"", "#526064"}},
        {".codespellrc", PresetIcon{"󰓆", "#239140"}},
        {".condarc", PresetIcon{"", "#2d751c"}},
        {".dockerignore", PresetIcon{"󰡨", "#2e5f99"}},
        {".ds_store", PresetIcon{"", "#41535b"}},
        {".editorconfig", PresetIcon{"", "#333030"}},
        {".env", PresetIcon{"", "#32310d"}},
        {".eslintignore", PresetIcon{"", "#4b32c3"}},
        {".eslintrc", PresetIcon{"", "#4b32c3"}},
        {".git-blame-ignore-revs", PresetIcon{"", "#b83a1d"}},
        {".gitattributes", PresetIcon{"", "#b83a1d"}},
        {".gitconfig", PresetIcon{"", "#b83a1d"}},
        {".gitignore", PresetIcon{"", "#b83a1d"}},
        {".gitlab-ci.yml", PresetIcon{"", "#aa321f"}},
        {".gitmodules", PresetIcon{"", "#b83a1d"}},
        {".gtkrc-2.0", PresetIcon{"", "#333333"}},
        {".gvimrc", PresetIcon{"", "#017226"}},
        {".justfile", PresetIcon{"", "#526064"}},
        {".luacheckrc", PresetIcon{"", "#007abf"}},
        {".luaurc", PresetIcon{"", "#007abf"}},
        {".mailmap", PresetIcon{"󰊢", "#b83a1d"}},
        {".nanorc", PresetIcon{"", "#440077"}},
        {".npmignore", PresetIcon{"", "#ae1d38"}},
        {".npmrc", PresetIcon{"", "#ae1d38"}},
        {".nuxtrc", PresetIcon{"󱄆", "#00835f"}},
        {".nvmrc", PresetIcon{"", "#3f6b34"}},
        {".pnpmfile.cjs", PresetIcon{"", "#7c5601"}},
        {".pre-commit-config.yaml", PresetIcon{"󰛢", "#7c5a12"}},
        {".prettierignore", PresetIcon{"", "#3264b7"}},
        {".prettierrc", PresetIcon{"", "#3264b7"}},
        {".prettierrc.cjs", PresetIcon{"", "#3264b7"}},
        {".prettierrc.js", PresetIcon{"", "#3264b7"}},
        {".prettierrc.json", PresetIcon{"", "#3264b7"}},
        {".prettierrc.json5", PresetIcon{"", "#3264b7"}},
        {".prettierrc.mjs", PresetIcon{"", "#3264b7"}},
        {".prettierrc.toml", PresetIcon{"", "#3264b7"}},
        {".prettierrc.yaml", PresetIcon{"", "#3264b7"}},
        {".prettierrc.yml", PresetIcon{"", "#3264b7"}},
        {".pylintrc", PresetIcon{"", "#526064"}},
        {".settings.json", PresetIcon{"", "#643995"}},
        {".SRCINFO", PresetIcon{"󰣇", "#0b6f9e"}},
        {".vimrc", PresetIcon{"", "#017226"}},
        {".Xauthority", PresetIcon{"", "#ac3a12"}},
        {".xinitrc", PresetIcon{"", "#ac3a12"}},
        {".Xresources", PresetIcon{"", "#ac3a12"}},
        {".xsession", PresetIcon{"", "#ac3a12"}},
        {".zprofile", PresetIcon{"", "#447028"}},
        {".zshenv", PresetIcon{"", "#447028"}},
        {".zshrc", PresetIcon{"", "#447028"}},
        {"_gvimrc", PresetIcon{"", "#017226"}},
        {"_vimrc", PresetIcon{"", "#017226"}},
        {"AUTHORS", PresetIcon{"", "#6b4caa"}},
        {"AUTHORS.txt", PresetIcon{"", "#6b4caa"}},
        {"brewfile", PresetIcon{"", "#701516"}},
        {"bspwmrc", PresetIcon{"", "#2f2f2f"}},
        {"build", PresetIcon{"", "#447028"}},
        {"build.gradle", PresetIcon{"", "#005f87"}},
        {"build.zig.zon", PresetIcon{"", "#7b4d0e"}},
        {"bun.lock", PresetIcon{"", "#4e4946"}},
        {"bun.lockb", PresetIcon{"", "#4e4946"}},
        {"cantorrc", PresetIcon{"", "#1573b6"}},
        {"checkhealth", PresetIcon{"󰓙", "#3a5a7e"}},
        {"cmakelists.txt", PresetIcon{"", "#2c2d2f"}},
        {"code_of_conduct", PresetIcon{"", "#ab104a"}},
        {"code_of_conduct.md", PresetIcon{"", "#ab104a"}},
        {"commit_editmsg", PresetIcon{"", "#b83a1d"}},
        {"commitlint.config.js", PresetIcon{"󰜘", "#207067"}},
        {"commitlint.config.ts", PresetIcon{"󰜘", "#207067"}},
        {"compose.yaml", PresetIcon{"󰡨", "#2e5f99"}},
        {"compose.yml", PresetIcon{"󰡨", "#2e5f99"}},
        {"config", PresetIcon{"", "#526064"}},
        {"containerfile", PresetIcon{"󰡨", "#2e5f99"}},
        {"copying", PresetIcon{"", "#666620"}},
        {"copying.lesser", PresetIcon{"", "#666620"}},
        {"Directory.Build.props", PresetIcon{"", "#007abf"}},
        {"Directory.Build.targets", PresetIcon{"", "#007abf"}},
        {"Directory.Packages.props", PresetIcon{"", "#007abf"}},
        {"docker-compose.yaml", PresetIcon{"󰡨", "#2e5f99"}},
        {"docker-compose.yml", PresetIcon{"󰡨", "#2e5f99"}},
        {"dockerfile", PresetIcon{"󰡨", "#2e5f99"}},
        {"eslint.config.cjs", PresetIcon{"", "#4b32c3"}},
        {"eslint.config.js", PresetIcon{"", "#4b32c3"}},
        {"eslint.config.mjs", PresetIcon{"", "#4b32c3"}},
        {"eslint.config.ts", PresetIcon{"", "#4b32c3"}},
        {"ext_typoscript_setup.txt", PresetIcon{"", "#aa5a00"}},
        {"favicon.ico", PresetIcon{"", "#666620"}},
        {"fp-info-cache", PresetIcon{"", "#333333"}},
        {"fp-lib-table", PresetIcon{"", "#333333"}},
        {"FreeCAD.conf", PresetIcon{"", "#98262c"}},
        {"Gemfile", PresetIcon{"", "#701516"}},
        {"gnumakefile", PresetIcon{"", "#526064"}},
        {"go.mod", PresetIcon{"", "#0082a2"}},
        {"go.sum", PresetIcon{"", "#0082a2"}},
        {"go.work", PresetIcon{"", "#0082a2"}},
        {"gradle-wrapper.properties", PresetIcon{"", "#005f87"}},
        {"gradle.properties", PresetIcon{"", "#005f87"}},
        {"gradlew", PresetIcon{"", "#005f87"}},
        {"groovy", PresetIcon{"", "#384e5d"}},
        {"gruntfile.babel.js", PresetIcon{"", "#975122"}},
        {"gruntfile.coffee", PresetIcon{"", "#975122"}},
        {"gruntfile.js", PresetIcon{"", "#975122"}},
        {"gruntfile.ts", PresetIcon{"", "#975122"}},
        {"gtkrc", PresetIcon{"", "#333333"}},
        {"gulpfile.babel.js", PresetIcon{"", "#992e33"}},
        {"gulpfile.coffee", PresetIcon{"", "#992e33"}},
        {"gulpfile.js", PresetIcon{"", "#992e33"}},
        {"gulpfile.ts", PresetIcon{"", "#992e33"}},
        {"hypridle.conf", PresetIcon{"", "#008082"}},
        {"hyprland.conf", PresetIcon{"", "#008082"}},
        {"hyprlandd.conf", PresetIcon{"", "#008082"}},
        {"hyprlock.conf", PresetIcon{"", "#008082"}},
        {"hyprpaper.conf", PresetIcon{"", "#008082"}},
        {"hyprsunset.conf", PresetIcon{"", "#008082"}},
        {"i18n.config.js", PresetIcon{"󰗊", "#515987"}},
        {"i18n.config.ts", PresetIcon{"󰗊", "#515987"}},
        {"i3blocks.conf", PresetIcon{"", "#2e2f30"}},
        {"i3status.conf", PresetIcon{"", "#2e2f30"}},
        {"index.theme", PresetIcon{"", "#1e7b4a"}},
        {"ionic.config.json", PresetIcon{"", "#355fa5"}},
        {"Jenkinsfile", PresetIcon{"", "#9e2a26"}},
        {"justfile", PresetIcon{"", "#526064"}},
        {"kalgebrarc", PresetIcon{"", "#1573b6"}},
        {"kdeglobals", PresetIcon{"", "#1573b6"}},
        {"kdenlive-layoutsrc", PresetIcon{"", "#425c79"}},
        {"kdenliverc", PresetIcon{"", "#425c79"}},
        {"kritadisplayrc", PresetIcon{"", "#a12ea7"}},
        {"kritarc", PresetIcon{"", "#a12ea7"}},
        {"license", PresetIcon{"", "#686020"}},
        {"license.md", PresetIcon{"", "#686020"}},
        {"lxde-rc.xml", PresetIcon{"", "#606060"}},
        {"lxqt.conf", PresetIcon{"", "#016e9e"}},
        {"makefile", PresetIcon{"", "#526064"}},
        {"mix.lock", PresetIcon{"", "#6b4d83"}},
        {"mpv.conf", PresetIcon{"", "#3b1342"}},
        {"next.config.cjs", PresetIcon{"", "#333333"}},
        {"next.config.js", PresetIcon{"", "#333333"}},
        {"next.config.ts", PresetIcon{"", "#333333"}},
        {"node_modules", PresetIcon{"", "#ae1d38"}},
        {"nuxt.config.cjs", PresetIcon{"󱄆", "#00835f"}},
        {"nuxt.config.js", PresetIcon{"󱄆", "#00835f"}},
        {"nuxt.config.mjs", PresetIcon{"󱄆", "#00835f"}},
        {"nuxt.config.ts", PresetIcon{"󱄆", "#00835f"}},
        {"package-lock.json", PresetIcon{"", "#7a0d21"}},
        {"package.json", PresetIcon{"", "#ae1d38"}},
        {"PKGBUILD", PresetIcon{"", "#0b6f9e"}},
        {"platformio.ini", PresetIcon{"", "#a4571d"}},
        {"playwright.config.cjs", PresetIcon{"", "#238226"}},
        {"playwright.config.cts", PresetIcon{"", "#238226"}},
        {"playwright.config.js", PresetIcon{"", "#238226"}},
        {"playwright.config.mjs", PresetIcon{"", "#238226"}},
        {"playwright.config.mts", PresetIcon{"", "#238226"}},
        {"playwright.config.ts", PresetIcon{"", "#238226"}},
        {"pnpm-lock.yaml", PresetIcon{"", "#7c5601"}},
        {"pnpm-workspace.yaml", PresetIcon{"", "#7c5601"}},
        {"pom.xml", PresetIcon{"", "#7a0d21"}},
        {"prettier.config.cjs", PresetIcon{"", "#3264b7"}},
        {"prettier.config.js", PresetIcon{"", "#3264b7"}},
        {"prettier.config.mjs", PresetIcon{"", "#3264b7"}},
        {"prettier.config.ts", PresetIcon{"", "#3264b7"}},
        {"prisma.config.mts", PresetIcon{"", "#444da2"}},
        {"prisma.config.ts", PresetIcon{"", "#444da2"}},
        {"procfile", PresetIcon{"", "#6b4d83"}},
        {"PrusaSlicer.ini", PresetIcon{"", "#9d4717"}},
        {"PrusaSlicerGcodeViewer.ini", PresetIcon{"", "#9d4717"}},
        {"py.typed", PresetIcon{"", "#805e02"}},
        {"QtProject.conf", PresetIcon{"", "#2b8937"}},
        {"rakefile", PresetIcon{"", "#701516"}},
        {"readme", PresetIcon{"󰂺", "#2f2f2f"}},
        {"readme.md", PresetIcon{"󰂺", "#2f2f2f"}},
        {"rmd", PresetIcon{"", "#36677c"}},
        {"robots.txt", PresetIcon{"󰚩", "#465470"}},
        {"security", PresetIcon{"󰒃", "#3f4143"}},
        {"security.md", PresetIcon{"󰒃", "#3f4143"}},
        {"settings.gradle", PresetIcon{"", "#005f87"}},
        {"svelte.config.js", PresetIcon{"", "#bf2e00"}},
        {"sxhkdrc", PresetIcon{"", "#2f2f2f"}},
        {"sym-lib-table", PresetIcon{"", "#333333"}},
        {"tailwind.config.js", PresetIcon{"󱏿", "#158197"}},
        {"tailwind.config.mjs", PresetIcon{"󱏿", "#158197"}},
        {"tailwind.config.ts", PresetIcon{"󱏿", "#158197"}},
        {"tmux.conf", PresetIcon{"", "#0f8c13"}},
        {"tmux.conf.local", PresetIcon{"", "#0f8c13"}},
        {"tsconfig.json", PresetIcon{"", "#36677c"}},
        {"unlicense", PresetIcon{"", "#686020"}},
        {"vagrantfile", PresetIcon{"", "#104abf"}},
        {"vercel.json", PresetIcon{"", "#333333"}},
        {"vite.config.cjs", PresetIcon{"", "#805400"}},
        {"vite.config.cts", PresetIcon{"", "#805400"}},
        {"vite.config.js", PresetIcon{"", "#805400"}},
        {"vite.config.mjs", PresetIcon{"", "#805400"}},
        {"vite.config.mts", PresetIcon{"", "#805400"}},
        {"vite.config.ts", PresetIcon{"", "#805400"}},
        {"vitest.config.cjs", PresetIcon{"", "#4d6712"}},
        {"vitest.config.cts", PresetIcon{"", "#4d6712"}},
        {"vitest.config.js", PresetIcon{"", "#4d6712"}},
        {"vitest.config.mjs", PresetIcon{"", "#4d6712"}},
        {"vitest.config.mts", PresetIcon{"", "#4d6712"}},
        {"vitest.config.ts", PresetIcon{"", "#4d6712"}},
        {"vlcrc", PresetIcon{"󰕼", "#9f5100"}},
        {"webpack", PresetIcon{"󰜫", "#36677c"}},
        {"weston.ini", PresetIcon{"", "#805e00"}},
        {"workspace", PresetIcon{"", "#447028"}},
        {"wrangler.jsonc", PresetIcon{"", "#a35615"}},
        {"wrangler.toml", PresetIcon{"", "#a35615"}},
        {"xdph.conf", PresetIcon{"", "#008082"}},
        {"xmobarrc", PresetIcon{"", "#a9333e"}},
        {"xmobarrc.hs", PresetIcon{"", "#a9333e"}},
        {"xmonad.hs", PresetIcon{"", "#a9333e"}},
        {"xorg.conf", PresetIcon{"", "#ac3a12"}},
        {"xsettingsd.conf", PresetIcon{"", "#ac3a12"}},
    };
    return s_files;
}

inline const std::unordered_map<std::string_view, PresetIcon>& getPresetExts() {
    static const std::unordered_map<std::string_view, PresetIcon> s_exts = {
        {"3gp", PresetIcon{"", "#7e4c10"}},
        {"3mf", PresetIcon{"󰆧", "#5b5b5b"}},
        {"7z", PresetIcon{"", "#76520c"}},
        {"a", PresetIcon{"", "#494a47"}},
        {"aac", PresetIcon{"", "#0075aa"}},
        {"ada", PresetIcon{"", "#3b69aa"}},
        {"adb", PresetIcon{"", "#3b69aa"}},
        {"ads", PresetIcon{"", "#6b4d83"}},
        {"ai", PresetIcon{"", "#666620"}},
        {"aif", PresetIcon{"", "#0075aa"}},
        {"aiff", PresetIcon{"", "#0075aa"}},
        {"android", PresetIcon{"", "#277e3e"}},
        {"ape", PresetIcon{"", "#0075aa"}},
        {"apk", PresetIcon{"", "#277e3e"}},
        {"apl", PresetIcon{"", "#1b7936"}},
        {"app", PresetIcon{"", "#9f0500"}},
        {"applescript", PresetIcon{"", "#526064"}},
        {"asc", PresetIcon{"󰦝", "#41525f"}},
        {"asm", PresetIcon{"", "#006d8e"}},
        {"ass", PresetIcon{"󰨖", "#805c0a"}},
        {"astro", PresetIcon{"", "#aa2f4d"}},
        {"avif", PresetIcon{"", "#6b4d83"}},
        {"awk", PresetIcon{"", "#3a4446"}},
        {"azcli", PresetIcon{"", "#005a9f"}},
        {"bak", PresetIcon{"󰁯", "#526064"}},
        {"bash", PresetIcon{"", "#447028"}},
        {"bat", PresetIcon{"", "#40500f"}},
        {"bazel", PresetIcon{"", "#447028"}},
        {"bib", PresetIcon{"󱉟", "#666620"}},
        {"bicep", PresetIcon{"", "#36677c"}},
        {"bicepparam", PresetIcon{"", "#6a4d77"}},
        {"bin", PresetIcon{"", "#9f0500"}},
        {"blade.php", PresetIcon{"", "#a0372b"}},
        {"blend", PresetIcon{"󰂫", "#9c4f00"}},
        {"blp", PresetIcon{"󰺾", "#3a6497"}},
        {"bmp", PresetIcon{"", "#6b4d83"}},
        {"bqn", PresetIcon{"", "#1b7936"}},
        {"brep", PresetIcon{"󰻫", "#576342"}},
        {"bz", PresetIcon{"", "#76520c"}},
        {"bz2", PresetIcon{"", "#76520c"}},
        {"bz3", PresetIcon{"", "#76520c"}},
        {"bzl", PresetIcon{"", "#447028"}},
        {"c", PresetIcon{"", "#3b69aa"}},
        {"c++", PresetIcon{"", "#a23253"}},
        {"cache", PresetIcon{"", "#333333"}},
        {"cast", PresetIcon{"", "#7e4c10"}},
        {"cbl", PresetIcon{"", "#005ca5"}},
        {"cc", PresetIcon{"", "#a23253"}},
        {"ccm", PresetIcon{"", "#a23253"}},
        {"cfc", PresetIcon{"", "#017b8c"}},
        {"cfg", PresetIcon{"", "#526064"}},
        {"cfm", PresetIcon{"", "#017b8c"}},
        {"cjs", PresetIcon{"", "#666620"}},
        {"clj", PresetIcon{"", "#466024"}},
        {"cljc", PresetIcon{"", "#466024"}},
        {"cljd", PresetIcon{"", "#36677c"}},
        {"cljs", PresetIcon{"", "#36677c"}},
        {"cmake", PresetIcon{"", "#2c2d2f"}},
        {"cob", PresetIcon{"", "#005ca5"}},
        {"cobol", PresetIcon{"", "#005ca5"}},
        {"coffee", PresetIcon{"", "#666620"}},
        {"conda", PresetIcon{"", "#2d751c"}},
        {"conf", PresetIcon{"", "#526064"}},
        {"config.ru", PresetIcon{"", "#701516"}},
        {"cow", PresetIcon{"󰆚", "#70421b"}},
        {"cp", PresetIcon{"", "#36677c"}},
        {"cpp", PresetIcon{"", "#36677c"}},
        {"cppm", PresetIcon{"", "#36677c"}},
        {"cpy", PresetIcon{"", "#005ca5"}},
        {"cr", PresetIcon{"", "#434343"}},
        {"crdownload", PresetIcon{"", "#226654"}},
        {"cs", PresetIcon{"󰌛", "#434d04"}},
        {"csh", PresetIcon{"", "#3a4446"}},
        {"cshtml", PresetIcon{"󱦗", "#512bd4"}},
        {"cson", PresetIcon{"", "#666620"}},
        {"csproj", PresetIcon{"󰪮", "#512bd4"}},
        {"css", PresetIcon{"", "#663399"}},
        {"csv", PresetIcon{"", "#447028"}},
        {"cts", PresetIcon{"", "#36677c"}},
        {"cu", PresetIcon{"", "#447028"}},
        {"cue", PresetIcon{"󰲹", "#764a57"}},
        {"cuh", PresetIcon{"", "#6b4d83"}},
        {"cxx", PresetIcon{"", "#36677c"}},
        {"cxxm", PresetIcon{"", "#36677c"}},
        {"d", PresetIcon{"", "#842b25"}},
        {"d.ts", PresetIcon{"", "#6a4c2a"}},
        {"dart", PresetIcon{"", "#03589c"}},
        {"db", PresetIcon{"", "#494848"}},
        {"dconf", PresetIcon{"", "#333333"}},
        {"desktop", PresetIcon{"", "#563d7c"}},
        {"diff", PresetIcon{"", "#41535b"}},
        {"dll", PresetIcon{"", "#4d2c0b"}},
        {"doc", PresetIcon{"󰈬", "#185abd"}},
        {"Dockerfile", PresetIcon{"󰡨", "#2e5f99"}},
        {"dockerignore", PresetIcon{"󰡨", "#2e5f99"}},
        {"docx", PresetIcon{"󰈬", "#185abd"}},
        {"dot", PresetIcon{"󱁉", "#244a6a"}},
        {"download", PresetIcon{"", "#226654"}},
        {"drl", PresetIcon{"", "#553a3a"}},
        {"dropbox", PresetIcon{"", "#0049be"}},
        {"dump", PresetIcon{"", "#494848"}},
        {"dwg", PresetIcon{"󰻫", "#576342"}},
        {"dxf", PresetIcon{"󰻫", "#576342"}},
        {"ebook", PresetIcon{"", "#755836"}},
        {"ebuild", PresetIcon{"", "#4c416e"}},
        {"edn", PresetIcon{"", "#36677c"}},
        {"eex", PresetIcon{"", "#6b4d83"}},
        {"ejs", PresetIcon{"", "#666620"}},
        {"el", PresetIcon{"", "#61568e"}},
        {"elc", PresetIcon{"", "#61568e"}},
        {"elf", PresetIcon{"", "#9f0500"}},
        {"elm", PresetIcon{"", "#36677c"}},
        {"eln", PresetIcon{"", "#61568e"}},
        {"env", PresetIcon{"", "#32310d"}},
        {"eot", PresetIcon{"", "#2f2f2f"}},
        {"epp", PresetIcon{"", "#80530d"}},
        {"epub", PresetIcon{"", "#755836"}},
        {"erb", PresetIcon{"", "#701516"}},
        {"erl", PresetIcon{"", "#8a2b72"}},
        {"ex", PresetIcon{"", "#6b4d83"}},
        {"exe", PresetIcon{"", "#9f0500"}},
        {"exs", PresetIcon{"", "#6b4d83"}},
        {"f#", PresetIcon{"", "#36677c"}},
        {"f3d", PresetIcon{"󰻫", "#576342"}},
        {"f90", PresetIcon{"󱈚", "#563b70"}},
        {"fbx", PresetIcon{"󰆧", "#5b5b5b"}},
        {"fcbak", PresetIcon{"", "#98262c"}},
        {"fcmacro", PresetIcon{"", "#98262c"}},
        {"fcmat", PresetIcon{"", "#98262c"}},
        {"fcparam", PresetIcon{"", "#98262c"}},
        {"fcscript", PresetIcon{"", "#98262c"}},
        {"fcstd", PresetIcon{"", "#98262c"}},
        {"fcstd1", PresetIcon{"", "#98262c"}},
        {"fctb", PresetIcon{"", "#98262c"}},
        {"fctl", PresetIcon{"", "#98262c"}},
        {"fdmdownload", PresetIcon{"", "#226654"}},
        {"feature", PresetIcon{"", "#007e12"}},
        {"fish", PresetIcon{"", "#3a4446"}},
        {"flac", PresetIcon{"", "#005880"}},
        {"flc", PresetIcon{"", "#2f2f2f"}},
        {"flf", PresetIcon{"", "#2f2f2f"}},
        {"fnl", PresetIcon{"", "#33312b"}},
        {"fodg", PresetIcon{"", "#333211"}},
        {"fodp", PresetIcon{"", "#7f4e22"}},
        {"fods", PresetIcon{"", "#28541a"}},
        {"fodt", PresetIcon{"", "#16667e"}},
        {"frag", PresetIcon{"", "#40647c"}},
        {"fs", PresetIcon{"", "#36677c"}},
        {"fsi", PresetIcon{"", "#36677c"}},
        {"fsscript", PresetIcon{"", "#36677c"}},
        {"fsx", PresetIcon{"", "#36677c"}},
        {"gcode", PresetIcon{"󰐫", "#0f5582"}},
        {"gd", PresetIcon{"", "#526064"}},
        {"gemspec", PresetIcon{"", "#701516"}},
        {"geom", PresetIcon{"", "#40647c"}},
        {"gif", PresetIcon{"", "#6b4d83"}},
        {"git", PresetIcon{"", "#b5391e"}},
        {"glb", PresetIcon{"", "#80581e"}},
        {"gleam", PresetIcon{"", "#553a51"}},
        {"glsl", PresetIcon{"", "#40647c"}},
        {"gnumakefile", PresetIcon{"", "#526064"}},
        {"go", PresetIcon{"", "#0082a2"}},
        {"godot", PresetIcon{"", "#526064"}},
        {"gpr", PresetIcon{"", "#526064"}},
        {"gql", PresetIcon{"", "#ac2880"}},
        {"gradle", PresetIcon{"", "#005f87"}},
        {"graphql", PresetIcon{"", "#ac2880"}},
        {"gresource", PresetIcon{"", "#333333"}},
        {"gv", PresetIcon{"󱁉", "#244a6a"}},
        {"gz", PresetIcon{"", "#76520c"}},
        {"h", PresetIcon{"", "#6b4d83"}},
        {"haml", PresetIcon{"", "#2f2f2d"}},
        {"hbs", PresetIcon{"", "#a04f1d"}},
        {"heex", PresetIcon{"", "#6b4d83"}},
        {"hex", PresetIcon{"", "#224abf"}},
        {"hh", PresetIcon{"", "#6b4d83"}},
        {"hpp", PresetIcon{"", "#6b4d83"}},
        {"hrl", PresetIcon{"", "#8a2b72"}},
        {"hs", PresetIcon{"", "#6b4d83"}},
        {"htm", PresetIcon{"", "#aa391c"}},
        {"html", PresetIcon{"", "#ab3a1c"}},
        {"http", PresetIcon{"", "#006a95"}},
        {"huff", PresetIcon{"󰡘", "#4242c7"}},
        {"hurl", PresetIcon{"", "#bf0266"}},
        {"hx", PresetIcon{"", "#9c5715"}},
        {"hxx", PresetIcon{"", "#6b4d83"}},
        {"ical", PresetIcon{"", "#2b2e83"}},
        {"icalendar", PresetIcon{"", "#2b2e83"}},
        {"ico", PresetIcon{"", "#666620"}},
        {"ics", PresetIcon{"", "#2b2e83"}},
        {"ifb", PresetIcon{"", "#2b2e83"}},
        {"ifc", PresetIcon{"󰻫", "#576342"}},
        {"ige", PresetIcon{"󰻫", "#576342"}},
        {"iges", PresetIcon{"󰻫", "#576342"}},
        {"igs", PresetIcon{"󰻫", "#576342"}},
        {"image", PresetIcon{"", "#453f43"}},
        {"img", PresetIcon{"", "#453f43"}},
        {"import", PresetIcon{"", "#2f2f2f"}},
        {"info", PresetIcon{"", "#333329"}},
        {"ini", PresetIcon{"", "#526064"}},
        {"ino", PresetIcon{"", "#397981"}},
        {"ipynb", PresetIcon{"", "#a35301"}},
        {"iso", PresetIcon{"", "#453f43"}},
        {"ixx", PresetIcon{"", "#36677c"}},
        {"jar", PresetIcon{"", "#805834"}},
        {"java", PresetIcon{"", "#992e33"}},
        {"jl", PresetIcon{"", "#6c4b7c"}},
        {"jpeg", PresetIcon{"", "#6b4d83"}},
        {"jpg", PresetIcon{"", "#6b4d83"}},
        {"js", PresetIcon{"", "#666620"}},
        {"json", PresetIcon{"", "#666620"}},
        {"json5", PresetIcon{"", "#666620"}},
        {"jsonc", PresetIcon{"", "#666620"}},
        {"jsx", PresetIcon{"", "#158197"}},
        {"jwmrc", PresetIcon{"", "#005a9a"}},
        {"jxl", PresetIcon{"", "#6b4d83"}},
        {"kbx", PresetIcon{"󰯄", "#565856"}},
        {"kdb", PresetIcon{"", "#3e7427"}},
        {"kdbx", PresetIcon{"", "#3e7427"}},
        {"kdenlive", PresetIcon{"", "#425c79"}},
        {"kdenlivetitle", PresetIcon{"", "#425c79"}},
        {"kicad_dru", PresetIcon{"", "#333333"}},
        {"kicad_mod", PresetIcon{"", "#333333"}},
        {"kicad_pcb", PresetIcon{"", "#333333"}},
        {"kicad_prl", PresetIcon{"", "#333333"}},
        {"kicad_pro", PresetIcon{"", "#333333"}},
        {"kicad_sch", PresetIcon{"", "#333333"}},
        {"kicad_sym", PresetIcon{"", "#333333"}},
        {"kicad_wks", PresetIcon{"", "#333333"}},
        {"ko", PresetIcon{"", "#494a47"}},
        {"kpp", PresetIcon{"", "#a12ea7"}},
        {"kra", PresetIcon{"", "#a12ea7"}},
        {"krz", PresetIcon{"", "#a12ea7"}},
        {"ksh", PresetIcon{"", "#3a4446"}},
        {"kt", PresetIcon{"", "#5f3ebf"}},
        {"kts", PresetIcon{"", "#5f3ebf"}},
        {"lck", PresetIcon{"", "#5e5e5e"}},
        {"leex", PresetIcon{"", "#6b4d83"}},
        {"less", PresetIcon{"", "#563d7c"}},
        {"lff", PresetIcon{"", "#2f2f2f"}},
        {"lhs", PresetIcon{"", "#6b4d83"}},
        {"lib", PresetIcon{"", "#4d2c0b"}},
        {"license", PresetIcon{"", "#666620"}},
        {"liquid", PresetIcon{"", "#4a6024"}},
        {"lock", PresetIcon{"", "#5e5e5e"}},
        {"log", PresetIcon{"󰌱", "#4a4a4a"}},
        {"lrc", PresetIcon{"󰨖", "#805c0a"}},
        {"lua", PresetIcon{"", "#366b8a"}},
        {"luac", PresetIcon{"", "#366b8a"}},
        {"luau", PresetIcon{"", "#007abf"}},
        {"m", PresetIcon{"", "#3b69aa"}},
        {"m3u", PresetIcon{"󰲹", "#764a57"}},
        {"m3u8", PresetIcon{"󰲹", "#764a57"}},
        {"m4a", PresetIcon{"", "#0075aa"}},
        {"m4v", PresetIcon{"", "#7e4c10"}},
        {"magnet", PresetIcon{"", "#a51b16"}},
        {"makefile", PresetIcon{"", "#526064"}},
        {"markdown", PresetIcon{"", "#4a4a4a"}},
        {"material", PresetIcon{"", "#8a2b72"}},
        {"md", PresetIcon{"", "#4a4a4a"}},
        {"md5", PresetIcon{"󰕥", "#5d5975"}},
        {"mdx", PresetIcon{"", "#36677c"}},
        {"mint", PresetIcon{"󰌪", "#44604a"}},
        {"mjs", PresetIcon{"", "#504b1e"}},
        {"mk", PresetIcon{"", "#526064"}},
        {"mkv", PresetIcon{"", "#7e4c10"}},
        {"ml", PresetIcon{"", "#975122"}},
        {"mli", PresetIcon{"", "#975122"}},
        {"mm", PresetIcon{"", "#36677c"}},
        {"mo", PresetIcon{"", "#654ca7"}},
        {"mobi", PresetIcon{"", "#755836"}},
        {"mojo", PresetIcon{"", "#bf3917"}},
        {"mov", PresetIcon{"", "#7e4c10"}},
        {"mp3", PresetIcon{"", "#0075aa"}},
        {"mp4", PresetIcon{"", "#7e4c10"}},
        {"mpp", PresetIcon{"", "#36677c"}},
        {"msf", PresetIcon{"", "#0e5ca9"}},
        {"mts", PresetIcon{"", "#36677c"}},
        {"mustache", PresetIcon{"", "#975122"}},
        {"nfo", PresetIcon{"", "#333329"}},
        {"nim", PresetIcon{"", "#514700"}},
        {"nix", PresetIcon{"", "#3f5d72"}},
        {"norg", PresetIcon{"", "#365a8e"}},
        {"nswag", PresetIcon{"", "#427516"}},
        {"nu", PresetIcon{"", "#276f4e"}},
        {"o", PresetIcon{"", "#9f0500"}},
        {"obj", PresetIcon{"󰆧", "#5b5b5b"}},
        {"odf", PresetIcon{"", "#aa3c64"}},
        {"odg", PresetIcon{"", "#333211"}},
        {"odin", PresetIcon{"󰟢", "#2a629e"}},
        {"odp", PresetIcon{"", "#7f4e22"}},
        {"ods", PresetIcon{"", "#28541a"}},
        {"odt", PresetIcon{"", "#16667e"}},
        {"oga", PresetIcon{"", "#005880"}},
        {"ogg", PresetIcon{"", "#005880"}},
        {"ogv", PresetIcon{"", "#7e4c10"}},
        {"ogx", PresetIcon{"", "#7e4c10"}},
        {"opus", PresetIcon{"", "#005880"}},
        {"org", PresetIcon{"", "#4f7166"}},
        {"otf", PresetIcon{"", "#2f2f2f"}},
        {"out", PresetIcon{"", "#9f0500"}},
        {"part", PresetIcon{"", "#226654"}},
        {"patch", PresetIcon{"", "#41535b"}},
        {"pck", PresetIcon{"", "#526064"}},
        {"pcm", PresetIcon{"", "#005880"}},
        {"pdf", PresetIcon{"", "#b30b00"}},
        {"php", PresetIcon{"", "#6b4d83"}},
        {"pl", PresetIcon{"", "#36677c"}},
        {"pls", PresetIcon{"󰲹", "#764a57"}},
        {"ply", PresetIcon{"󰆧", "#5b5b5b"}},
        {"pm", PresetIcon{"", "#36677c"}},
        {"png", PresetIcon{"", "#6b4d83"}},
        {"po", PresetIcon{"", "#1c708e"}},
        {"pot", PresetIcon{"", "#1c708e"}},
        {"pp", PresetIcon{"", "#80530d"}},
        {"ppt", PresetIcon{"󰈧", "#983826"}},
        {"pptx", PresetIcon{"󰈧", "#983826"}},
        {"prisma", PresetIcon{"", "#444da2"}},
        {"pro", PresetIcon{"", "#725c2a"}},
        {"ps1", PresetIcon{"󰨊", "#325698"}},
        {"psb", PresetIcon{"", "#36677c"}},
        {"psd", PresetIcon{"", "#36677c"}},
        {"psd1", PresetIcon{"󰨊", "#4f5893"}},
        {"psm1", PresetIcon{"󰨊", "#4f5893"}},
        {"pub", PresetIcon{"󰷖", "#4c422f"}},
        {"pxd", PresetIcon{"", "#3c6f98"}},
        {"pxi", PresetIcon{"", "#3c6f98"}},
        {"py", PresetIcon{"", "#805e02"}},
        {"pyc", PresetIcon{"", "#332d1d"}},
        {"pyd", PresetIcon{"", "#332d1d"}},
        {"pyi", PresetIcon{"", "#805e02"}},
        {"pyo", PresetIcon{"", "#332d1d"}},
        {"pyw", PresetIcon{"", "#3c6f98"}},
        {"pyx", PresetIcon{"", "#3c6f98"}},
        {"qm", PresetIcon{"", "#1c708e"}},
        {"qml", PresetIcon{"", "#2b8937"}},
        {"qrc", PresetIcon{"", "#2b8937"}},
        {"qss", PresetIcon{"", "#2b8937"}},
        {"query", PresetIcon{"", "#607035"}},
        {"R", PresetIcon{"󰟔", "#1a4c8c"}},
        {"r", PresetIcon{"󰟔", "#1a4c8c"}},
        {"rake", PresetIcon{"", "#701516"}},
        {"rar", PresetIcon{"", "#76520c"}},
        {"rasi", PresetIcon{"", "#666620"}},
        {"razor", PresetIcon{"󱦘", "#512bd4"}},
        {"rb", PresetIcon{"", "#701516"}},
        {"res", PresetIcon{"", "#992e33"}},
        {"resi", PresetIcon{"", "#a33759"}},
        {"rlib", PresetIcon{"", "#6f5242"}},
        {"rmd", PresetIcon{"", "#36677c"}},
        {"rproj", PresetIcon{"󰗆", "#286844"}},
        {"rs", PresetIcon{"", "#6f5242"}},
        {"rss", PresetIcon{"", "#7e4e1e"}},
        {"s", PresetIcon{"", "#005594"}},
        {"sass", PresetIcon{"", "#a33759"}},
        {"sbt", PresetIcon{"", "#992e33"}},
        {"sc", PresetIcon{"", "#992e33"}},
        {"scad", PresetIcon{"", "#53480f"}},
        {"scala", PresetIcon{"", "#992e33"}},
        {"scm", PresetIcon{"󰘧", "#303030"}},
        {"scss", PresetIcon{"", "#a33759"}},
        {"sh", PresetIcon{"", "#3a4446"}},
        {"sha1", PresetIcon{"󰕥", "#5d5975"}},
        {"sha224", PresetIcon{"󰕥", "#5d5975"}},
        {"sha256", PresetIcon{"󰕥", "#5d5975"}},
        {"sha384", PresetIcon{"󰕥", "#5d5975"}},
        {"sha512", PresetIcon{"󰕥", "#5d5975"}},
        {"sig", PresetIcon{"󰘧", "#975122"}},
        {"signature", PresetIcon{"󰘧", "#975122"}},
        {"skp", PresetIcon{"󰻫", "#576342"}},
        {"sldasm", PresetIcon{"󰻫", "#576342"}},
        {"sldprt", PresetIcon{"󰻫", "#576342"}},
        {"slim", PresetIcon{"", "#aa391c"}},
        {"sln", PresetIcon{"", "#643995"}},
        {"slnx", PresetIcon{"", "#643995"}},
        {"slvs", PresetIcon{"󰻫", "#576342"}},
        {"sml", PresetIcon{"󰘧", "#975122"}},
        {"so", PresetIcon{"", "#494a47"}},
        {"sol", PresetIcon{"", "#36677c"}},
        {"spec.js", PresetIcon{"", "#666620"}},
        {"spec.jsx", PresetIcon{"", "#158197"}},
        {"spec.ts", PresetIcon{"", "#36677c"}},
        {"spec.tsx", PresetIcon{"", "#1354bf"}},
        {"spx", PresetIcon{"", "#005880"}},
        {"sql", PresetIcon{"", "#494848"}},
        {"sqlite", PresetIcon{"", "#494848"}},
        {"sqlite3", PresetIcon{"", "#494848"}},
        {"srt", PresetIcon{"󰨖", "#805c0a"}},
        {"ssa", PresetIcon{"󰨖", "#805c0a"}},
        {"ste", PresetIcon{"󰻫", "#576342"}},
        {"step", PresetIcon{"󰻫", "#576342"}},
        {"stl", PresetIcon{"󰆧", "#5b5b5b"}},
        {"stories.js", PresetIcon{"", "#aa2f59"}},
        {"stories.jsx", PresetIcon{"", "#aa2f59"}},
        {"stories.mjs", PresetIcon{"", "#aa2f59"}},
        {"stories.svelte", PresetIcon{"", "#aa2f59"}},
        {"stories.ts", PresetIcon{"", "#aa2f59"}},
        {"stories.tsx", PresetIcon{"", "#aa2f59"}},
        {"stories.vue", PresetIcon{"", "#aa2f59"}},
        {"stp", PresetIcon{"󰻫", "#576342"}},
        {"strings", PresetIcon{"", "#1c708e"}},
        {"styl", PresetIcon{"", "#466024"}},
        {"sub", PresetIcon{"󰨖", "#805c0a"}},
        {"sublime", PresetIcon{"", "#975122"}},
        {"suo", PresetIcon{"", "#643995"}},
        {"sv", PresetIcon{"󰍛", "#017226"}},
        {"svelte", PresetIcon{"", "#bf2e00"}},
        {"svg", PresetIcon{"󰜡", "#80581e"}},
        {"svgz", PresetIcon{"󰜡", "#80581e"}},
        {"svh", PresetIcon{"󰍛", "#017226"}},
        {"swift", PresetIcon{"", "#975122"}},
        {"t", PresetIcon{"", "#36677c"}},
        {"tbc", PresetIcon{"󰛓", "#1e5cb3"}},
        {"tcl", PresetIcon{"󰛓", "#1e5cb3"}},
        {"templ", PresetIcon{"", "#6e5e18"}},
        {"terminal", PresetIcon{"", "#217929"}},
        {"test.js", PresetIcon{"", "#666620"}},
        {"test.jsx", PresetIcon{"", "#158197"}},
        {"test.ts", PresetIcon{"", "#36677c"}},
        {"test.tsx", PresetIcon{"", "#1354bf"}},
        {"tex", PresetIcon{"", "#3d6117"}},
        {"tf", PresetIcon{"", "#4732af"}},
        {"tfvars", PresetIcon{"", "#4732af"}},
        {"tgz", PresetIcon{"", "#76520c"}},
        {"tmpl", PresetIcon{"", "#6e5e18"}},
        {"tmux", PresetIcon{"", "#0f8c13"}},
        {"toml", PresetIcon{"", "#753219"}},
        {"torrent", PresetIcon{"", "#226654"}},
        {"tres", PresetIcon{"", "#526064"}},
        {"ts", PresetIcon{"", "#36677c"}},
        {"tscn", PresetIcon{"", "#526064"}},
        {"tsconfig", PresetIcon{"", "#aa5a00"}},
        {"tsx", PresetIcon{"", "#1354bf"}},
        {"ttf", PresetIcon{"", "#2f2f2f"}},
        {"twig", PresetIcon{"", "#466024"}},
        {"txt", PresetIcon{"󰈙", "#447028"}},
        {"txz", PresetIcon{"", "#76520c"}},
        {"typ", PresetIcon{"", "#097d80"}},
        {"typoscript", PresetIcon{"", "#aa5a00"}},
        {"ui", PresetIcon{"", "#015bf0"}},
        {"v", PresetIcon{"󰍛", "#017226"}},
        {"vala", PresetIcon{"", "#5c2e8b"}},
        {"vert", PresetIcon{"", "#40647c"}},
        {"vh", PresetIcon{"󰍛", "#017226"}},
        {"vhd", PresetIcon{"󰍛", "#017226"}},
        {"vhdl", PresetIcon{"󰍛", "#017226"}},
        {"vi", PresetIcon{"", "#554203"}},
        {"vim", PresetIcon{"", "#017226"}},
        {"vsh", PresetIcon{"", "#3e5a7f"}},
        {"vsix", PresetIcon{"", "#643995"}},
        {"vue", PresetIcon{"", "#466024"}},
        {"wasm", PresetIcon{"", "#4539a4"}},
        {"wav", PresetIcon{"", "#0075aa"}},
        {"webm", PresetIcon{"", "#7e4c10"}},
        {"webmanifest", PresetIcon{"", "#504b1e"}},
        {"webp", PresetIcon{"", "#6b4d83"}},
        {"webpack", PresetIcon{"󰜫", "#36677c"}},
        {"wma", PresetIcon{"", "#0075aa"}},
        {"wmv", PresetIcon{"", "#7e4c10"}},
        {"woff", PresetIcon{"", "#2f2f2f"}},
        {"woff2", PresetIcon{"", "#2f2f2f"}},
        {"wrl", PresetIcon{"󰆧", "#5b5b5b"}},
        {"wrz", PresetIcon{"󰆧", "#5b5b5b"}},
        {"wv", PresetIcon{"", "#0075aa"}},
        {"wvc", PresetIcon{"", "#0075aa"}},
        {"x", PresetIcon{"", "#3b69aa"}},
        {"xaml", PresetIcon{"󰙳", "#512bd4"}},
        {"xcf", PresetIcon{"", "#4a4434"}},
        {"xcplayground", PresetIcon{"", "#975122"}},
        {"xcstrings", PresetIcon{"", "#1c708e"}},
        {"xls", PresetIcon{"󰈛", "#207245"}},
        {"xlsx", PresetIcon{"󰈛", "#207245"}},
        {"xm", PresetIcon{"", "#36677c"}},
        {"xml", PresetIcon{"󰗀", "#975122"}},
        {"xpi", PresetIcon{"", "#bf1401"}},
        {"xslt", PresetIcon{"󰗀", "#227193"}},
        {"xul", PresetIcon{"", "#975122"}},
        {"xz", PresetIcon{"", "#76520c"}},
        {"yaml", PresetIcon{"", "#526064"}},
        {"yml", PresetIcon{"", "#526064"}},
        {"zig", PresetIcon{"", "#7b4d0e"}},
        {"zip", PresetIcon{"", "#76520c"}},
        {"zsh", PresetIcon{"", "#447028"}},
        {"zst", PresetIcon{"", "#76520c"}},
        {"🔥", PresetIcon{"", "#bf3917"}},
    };
    return s_exts;
}

IconInfo getIcon(const std::filesystem::path& path, bool isDirectory,
                 bool isSymlink, bool isOpen,
                 std::optional<bool> isExecutableHint) {
    loadCustomIconsIfNeeded();
    const auto& custom = customIconsState();
    using namespace Theme::Colors;
    IconInfo customOut;

    // ссылка
    if (isSymlink) {
        if (applyCustomIcon(custom.files, QStringLiteral("symlink"), Teal(), customOut)) return customOut;
        return IconInfo{Glyph::FileSymlink, Teal()};
    }

    std::string filename = path.filename().string();
    std::string lowerFilename = filename;
    std::transform(lowerFilename.begin(), lowerFilename.end(), lowerFilename.begin(),
                   [](unsigned char c) { return std::tolower(c); });

    if (isDirectory) {
        const QString qName = QString::fromStdString(filename);
        const QString qLower = QString::fromStdString(lowerFilename);
        if (applyCustomIcon(custom.dirs, qName, Blue(), customOut)) return customOut;
        if (applyCustomIcon(custom.dirs, qLower, Blue(), customOut)) return customOut;
        if (lowerFilename == "tmp") {
            return IconInfo{Glyph::StickyPin, Yellow()};
        }

        const auto& presetDirs = getPresetDirs();
        if (auto it = presetDirs.find(filename); it != presetDirs.end()) {
            return IconInfo{QString::fromUtf8(it->second.glyph), mutedPresetColor(QColor(it->second.colorHex))};
        }
        if (auto it = presetDirs.find(lowerFilename); it != presetDirs.end()) {
            return IconInfo{QString::fromUtf8(it->second.glyph), mutedPresetColor(QColor(it->second.colorHex))};
        }

        if (isOpen) {
            if (applyCustomIcon(custom.dirs, QStringLiteral("open"), Blue(), customOut)) return customOut;
            if (applyCustomIcon(custom.dirs, QStringLiteral("default"), Blue(), customOut)) return customOut;
            return IconInfo{Glyph::FolderOpen, Blue()};
        }
        if (applyCustomIcon(custom.dirs, QStringLiteral("default"), Blue(), customOut)) return customOut;
        return IconInfo{Glyph::FolderClosed, Blue()};
    }

    const QString qName = QString::fromStdString(filename);
    const QString qLower = QString::fromStdString(lowerFilename);
    if (applyCustomIcon(custom.files, qName, Text(), customOut)) return customOut;
    if (applyCustomIcon(custom.files, qLower, Text(), customOut)) return customOut;

    std::string ext = path.extension().string();
    if (!ext.empty() && ext.front() == '.') {
        ext = ext.substr(1);
    }
    std::string lowerExt = ext;
    std::transform(lowerExt.begin(), lowerExt.end(), lowerExt.begin(),
                   [](unsigned char c) { return std::tolower(c); });

    if (!lowerExt.empty()) {
        if (applyCustomIcon(custom.exts, QString::fromStdString(lowerExt), Text(), customOut)) return customOut;
    }

    const auto& presetFiles = getPresetFiles();
    if (auto it = presetFiles.find(filename); it != presetFiles.end()) {
        return IconInfo{QString::fromUtf8(it->second.glyph), QColor(it->second.colorHex)};
    }
    if (auto it = presetFiles.find(lowerFilename); it != presetFiles.end()) {
        return IconInfo{QString::fromUtf8(it->second.glyph), QColor(it->second.colorHex)};
    }

    const auto& presetExts = getPresetExts();
    if (!lowerExt.empty()) {
        if (auto it = presetExts.find(lowerExt); it != presetExts.end()) {
            return IconInfo{QString::fromUtf8(it->second.glyph), mutedPresetColor(QColor(it->second.colorHex))};
        }
    }

    // исполняемые файлы
    if (lowerExt == "sh" || lowerExt == "bin" || lowerExt == "appimage") {
        if (applyCustomIcon(custom.files, QStringLiteral("exec"), Green(), customOut)) return customOut;
        return IconInfo{Glyph::Executable, Green()};
    }

    if (isExecutableHint.has_value()) {
        if (*isExecutableHint) {
            if (applyCustomIcon(custom.files, QStringLiteral("exec"), Green(), customOut)) return customOut;
            return IconInfo{Glyph::Executable, Green()};
        }
    } else {
        std::error_code ec;
        auto status = std::filesystem::status(path, ec);
        if (!ec) {
            using perms = std::filesystem::perms;
            bool isExec = (status.permissions() & (perms::owner_exec | perms::group_exec | perms::others_exec)) != perms::none;
            if (isExec) {
                if (applyCustomIcon(custom.files, QStringLiteral("exec"), Green(), customOut)) return customOut;
                return IconInfo{Glyph::Executable, Green()};
            }
        }
    }

    // дефолтный файл
    if (applyCustomIcon(custom.files, QStringLiteral("default"), Text(), customOut)) return customOut;
    return IconInfo{Glyph::FileDefault, Text()};
}

}
