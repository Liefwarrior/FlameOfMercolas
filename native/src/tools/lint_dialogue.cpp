// CLI content gate for Phase 12a Morrowind-style dialogue raws.
// Usage: granadad-lint-dialogue [content-dir]
// Exits 0 if content/raws/dialogue/*.json is complete, drawable, canon-clean,
// and cross-referenced against notables, factions, histories, leads, and
// letters; exits 1 with diagnostics on stderr otherwise.

#include <filesystem>
#include <iostream>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/dialogue_topics.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/letters.hpp"
#include "granadad/sim/notables.hpp"

int main(int argc, char** argv) {
    const std::filesystem::path contentRoot =
        (argc > 1 && argv[1] != nullptr && argv[1][0] != '\0')
            ? std::filesystem::path(argv[1])
            : granadad::content::contentDir();

    const granadad::sim::TopicCatalog catalog = granadad::sim::TopicCatalog::load(contentRoot);
    const granadad::sim::NotableRegistry notables =
        granadad::sim::NotableRegistry::load(contentRoot);
    const granadad::sim::FactionRegistry factions =
        granadad::sim::FactionRegistry::load(contentRoot);
    const granadad::sim::CasebookRaws casebook = granadad::sim::CasebookRaws::load(contentRoot);
    const granadad::sim::LetterRaws letters = granadad::sim::LetterRaws::load(contentRoot);

    bool failedLoad = false;
    if (!catalog.loaded()) {
        std::cerr << "FATAL: dialogue topics failed to load from "
                  << (contentRoot / "raws" / "dialogue").string() << '\n';
        failedLoad = true;
    }
    if (!notables.loaded()) {
        std::cerr << "FATAL: notables failed to load from " << contentRoot.string() << '\n';
        failedLoad = true;
    }
    if (!factions.loaded()) {
        std::cerr << "FATAL: factions failed to load from " << contentRoot.string() << '\n';
        failedLoad = true;
    }
    if (!casebook.loaded()) {
        std::cerr << "FATAL: casebook failed to load from " << contentRoot.string() << '\n';
        failedLoad = true;
    }
    if (!letters.loaded()) {
        std::cerr << "FATAL: letters failed to load from " << contentRoot.string() << '\n';
        failedLoad = true;
    }
    if (failedLoad) {
        return 1;
    }

    const std::vector<granadad::sim::DialogueLintIssue> issues =
        granadad::sim::lintDialogueCatalog(catalog, notables, factions, casebook, letters);
    if (!issues.empty()) {
        for (const granadad::sim::DialogueLintIssue& issue : issues) {
            std::cerr << "[" << issue.file << "] " << issue.subject << ": " << issue.message
                      << '\n';
        }
        std::cerr << "FAILED: " << issues.size() << " dialogue lint issue(s)\n";
        return 1;
    }

    std::cout << "ok: dialogue catalog clean (" << catalog.size() << " topics, "
              << catalog.personAnswers().size() << " person, " << catalog.jobAnswers().size()
              << " job, " << catalog.factionAnswers().size() << " faction, "
              << catalog.deflections().size() << " deflections)\n";
    return 0;
}
