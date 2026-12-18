#include "SimhiWord/WordSpellCheck.h"
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QVBoxLayout>
#include <algorithm>

namespace Simhi::Word {
namespace {

enum Tone { ToneNone = 0, ToneSac = 1, ToneHuyen = 2, ToneHoi = 3, ToneNga = 4, ToneNang = 5 };

struct DecomposedChar {
    QChar base;
    Tone tone = ToneNone;
    bool isVietnameseVowel = false;
};

DecomposedChar decomposeVnChar(QChar ch) {
    const QChar c = ch.toLower();
    struct MapEntry { char16_t ch; char16_t base; Tone tone; };
    static constexpr MapEntry kMap[] = {
        {u'a', u'a', ToneNone}, {u'á', u'a', ToneSac}, {u'à', u'a', ToneHuyen}, {u'ả', u'a', ToneHoi}, {u'ã', u'a', ToneNga}, {u'ạ', u'a', ToneNang},
        {u'ă', u'ă', ToneNone}, {u'ắ', u'ă', ToneSac}, {u'ằ', u'ă', ToneHuyen}, {u'ẳ', u'ă', ToneHoi}, {u'ẵ', u'ă', ToneNga}, {u'ặ', u'ă', ToneNang},
        {u'â', u'â', ToneNone}, {u'ấ', u'â', ToneSac}, {u'ầ', u'â', ToneHuyen}, {u'ẩ', u'â', ToneHoi}, {u'ẫ', u'â', ToneNga}, {u'ậ', u'â', ToneNang},
        {u'e', u'e', ToneNone}, {u'é', u'e', ToneSac}, {u'è', u'e', ToneHuyen}, {u'ẻ', u'e', ToneHoi}, {u'ẽ', u'e', ToneNga}, {u'ẹ', u'e', ToneNang},
        {u'ê', u'ê', ToneNone}, {u'ế', u'ê', ToneSac}, {u'ề', u'ê', ToneHuyen}, {u'ể', u'ê', ToneHoi}, {u'ễ', u'ê', ToneNga}, {u'ệ', u'ê', ToneNang},
        {u'i', u'i', ToneNone}, {u'í', u'i', ToneSac}, {u'ì', u'i', ToneHuyen}, {u'ỉ', u'i', ToneHoi}, {u'ĩ', u'i', ToneNga}, {u'ị', u'i', ToneNang},
        {u'o', u'o', ToneNone}, {u'ó', u'o', ToneSac}, {u'ò', u'o', ToneHuyen}, {u'ỏ', u'o', ToneHoi}, {u'õ', u'o', ToneNga}, {u'ọ', u'o', ToneNang},
        {u'ô', u'ô', ToneNone}, {u'ố', u'ô', ToneSac}, {u'ồ', u'ô', ToneHuyen}, {u'ổ', u'ô', ToneHoi}, {u'ỗ', u'ô', ToneNga}, {u'ộ', u'ô', ToneNang},
        {u'ơ', u'ơ', ToneNone}, {u'ớ', u'ơ', ToneSac}, {u'ờ', u'ơ', ToneHuyen}, {u'ở', u'ơ', ToneHoi}, {u'ỡ', u'ơ', ToneNga}, {u'ợ', u'ơ', ToneNang},
        {u'u', u'u', ToneNone}, {u'ú', u'u', ToneSac}, {u'ù', u'u', ToneHuyen}, {u'ủ', u'u', ToneHoi}, {u'ũ', u'u', ToneNga}, {u'ụ', u'u', ToneNang},
        {u'ư', u'ư', ToneNone}, {u'ứ', u'ư', ToneSac}, {u'ừ', u'ư', ToneHuyen}, {u'ử', u'ư', ToneHoi}, {u'ữ', u'ư', ToneNga}, {u'ự', u'ư', ToneNang},
        {u'y', u'y', ToneNone}, {u'ý', u'y', ToneSac}, {u'ỳ', u'y', ToneHuyen}, {u'ỷ', u'y', ToneHoi}, {u'ỹ', u'y', ToneNga}, {u'ỵ', u'y', ToneNang},
    };
    for (const auto &e : kMap) {
        if (c.unicode() == e.ch) return {QChar(e.base), e.tone, true};
    }
    return {c, ToneNone, false};
}

bool hasVietnameseDiacritic(const QString &word) {
    for (const QChar ch : word) {
        const QChar c = ch.toLower();
        if (c == u'đ') return true;
        const auto d = decomposeVnChar(c);
        if (d.tone != ToneNone || d.base == u'ă' || d.base == u'â' || d.base == u'ê' ||
            d.base == u'ô' || d.base == u'ơ' || d.base == u'ư') {
            return true;
        }
    }
    return false;
}

const QSet<QString> &validVnRhymes() {
    static const QSet<QString> rhymes{
        QStringLiteral("a"), QStringLiteral("ac"), QStringLiteral("ach"), QStringLiteral("ai"), QStringLiteral("am"),
        QStringLiteral("an"), QStringLiteral("ang"), QStringLiteral("anh"), QStringLiteral("ao"), QStringLiteral("ap"),
        QStringLiteral("at"), QStringLiteral("au"), QStringLiteral("ay"),
        QStringLiteral("ă"), QStringLiteral("ăc"), QStringLiteral("ăm"), QStringLiteral("ăn"), QStringLiteral("ăng"),
        QStringLiteral("ăp"), QStringLiteral("ăt"),
        QStringLiteral("â"), QStringLiteral("âc"), QStringLiteral("âm"), QStringLiteral("ân"), QStringLiteral("âng"),
        QStringLiteral("âp"), QStringLiteral("ât"), QStringLiteral("âu"), QStringLiteral("ây"),
        QStringLiteral("e"), QStringLiteral("ec"), QStringLiteral("em"), QStringLiteral("en"), QStringLiteral("eng"),
        QStringLiteral("eo"), QStringLiteral("ep"), QStringLiteral("et"),
        QStringLiteral("ê"), QStringLiteral("êch"), QStringLiteral("êm"), QStringLiteral("ên"), QStringLiteral("ênh"),
        QStringLiteral("êp"), QStringLiteral("êt"), QStringLiteral("êu"),
        QStringLiteral("i"), QStringLiteral("ia"), QStringLiteral("ich"), QStringLiteral("iêc"), QStringLiteral("iêm"),
        QStringLiteral("iên"), QStringLiteral("iêng"), QStringLiteral("iêp"), QStringLiteral("iêt"), QStringLiteral("iêu"),
        QStringLiteral("im"), QStringLiteral("in"), QStringLiteral("inh"), QStringLiteral("ip"), QStringLiteral("it"),
        QStringLiteral("iu"),
        QStringLiteral("o"), QStringLiteral("oa"), QStringLiteral("oac"), QStringLiteral("oach"), QStringLiteral("oai"),
        QStringLiteral("oam"), QStringLiteral("oan"), QStringLiteral("oang"), QStringLiteral("oanh"), QStringLiteral("oao"),
        QStringLiteral("oap"), QStringLiteral("oat"), QStringLiteral("oay"),
        QStringLiteral("oăc"), QStringLiteral("oăm"), QStringLiteral("oăn"), QStringLiteral("oăng"), QStringLiteral("oăp"),
        QStringLiteral("oăt"),
        QStringLiteral("oc"), QStringLiteral("oe"), QStringLiteral("oem"), QStringLiteral("oen"), QStringLiteral("oeo"),
        QStringLiteral("oet"), QStringLiteral("oi"), QStringLiteral("om"), QStringLiteral("on"), QStringLiteral("ong"),
        QStringLiteral("ooc"), QStringLiteral("oong"), QStringLiteral("op"), QStringLiteral("ot"),
        QStringLiteral("ô"), QStringLiteral("ôc"), QStringLiteral("ôi"), QStringLiteral("ôm"), QStringLiteral("ôn"),
        QStringLiteral("ông"), QStringLiteral("ôp"), QStringLiteral("ôt"),
        QStringLiteral("ơ"), QStringLiteral("ơi"), QStringLiteral("ơm"), QStringLiteral("ơn"), QStringLiteral("ơp"),
        QStringLiteral("ơt"),
        QStringLiteral("u"), QStringLiteral("ua"), QStringLiteral("uân"), QStringLiteral("uâng"), QStringLiteral("uât"),
        QStringLiteral("uây"), QStringLiteral("uc"), QStringLiteral("uê"), QStringLiteral("uêch"), QStringLiteral("uên"),
        QStringLiteral("uênh"), QStringLiteral("uêt"), QStringLiteral("ui"), QStringLiteral("um"), QStringLiteral("un"),
        QStringLiteral("ung"), QStringLiteral("uôc"), QStringLiteral("uôi"), QStringLiteral("uôm"), QStringLiteral("uôn"),
        QStringLiteral("uông"), QStringLiteral("uôt"), QStringLiteral("up"), QStringLiteral("ut"),
        QStringLiteral("uy"), QStringLiteral("uya"), QStringLiteral("uych"), QStringLiteral("uyên"), QStringLiteral("uyêt"),
        QStringLiteral("uyn"), QStringLiteral("uynh"), QStringLiteral("uyp"), QStringLiteral("uyt"), QStringLiteral("uyu"),
        QStringLiteral("ư"), QStringLiteral("ưa"), QStringLiteral("ưc"), QStringLiteral("ưi"), QStringLiteral("ưm"),
        QStringLiteral("ưn"), QStringLiteral("ưng"), QStringLiteral("ươc"), QStringLiteral("ươi"), QStringLiteral("ươm"),
        QStringLiteral("ươn"), QStringLiteral("ương"), QStringLiteral("ươp"), QStringLiteral("ươt"), QStringLiteral("ươu"),
        QStringLiteral("ưt"), QStringLiteral("ưu"),
        QStringLiteral("y"), QStringLiteral("yêm"), QStringLiteral("yên"), QStringLiteral("yêng"), QStringLiteral("yêt"),
        QStringLiteral("yêu")
    };
    return rhymes;
}

const QSet<QString> &builtInEnglishDictionary() {
    static const QSet<QString> dict{
        // Core function words & common vocabulary
        "a", "about", "above", "across", "act", "action", "active", "activity", "add", "address",
        "after", "again", "against", "age", "ago", "agree", "air", "all", "allow", "almost",
        "alone", "along", "already", "also", "although", "always", "am", "among", "amount", "an",
        "and", "animal", "another", "answer", "any", "anyone", "anything", "appear", "apply", "app",
        "apple", "april", "are", "area", "arm", "around", "art", "article", "as", "ask",
        "at", "august", "author", "auto", "available", "away",
        "back", "bad", "bag", "ball", "bank", "bar", "base", "basic", "be", "bear",
        "beat", "beautiful", "because", "become", "bed", "been", "before", "begin", "behind", "believe",
        "below", "best", "better", "between", "big", "bill", "bird", "bit", "black", "block",
        "blood", "blue", "board", "body", "book", "both", "bottom", "box", "boy", "break",
        "bring", "brother", "build", "building", "business", "but", "buy", "by",
        "call", "came", "can", "cannot", "car", "card", "care", "carry", "case", "cat",
        "cause", "cell", "center", "centre", "century", "certain", "chair", "chance", "change", "chapter",
        "character", "chart", "check", "child", "children", "choice", "choose", "church", "city", "class",
        "clean", "clear", "click", "close", "code", "cold", "color", "colour", "column", "come",
        "comment", "common", "company", "compare", "complete", "computer", "condition", "connect", "consider", "contain",
        "content", "continue", "control", "copy", "core", "correct", "cost", "could", "count", "country",
        "course", "cover", "create", "credit", "cross", "cup", "current", "custom", "cut",
        "dark", "data", "database", "date", "daughter", "day", "dead", "deal", "death", "december",
        "decide", "deep", "default", "define", "degree", "delete", "design", "desktop", "detail", "develop",
        "device", "did", "die", "different", "direct", "direction", "discover", "discuss", "display", "do",
        "doctor", "document", "does", "dog", "done", "door", "double", "down", "draft", "draw",
        "drive", "drop", "during", "each", "early", "earth", "east", "easy", "eat", "edit",
        "editor", "education", "effect", "eight", "either", "element", "else", "email", "empty", "end",
        "energy", "engine", "english", "enjoy", "enough", "enter", "error", "especially", "even", "evening",
        "event", "ever", "every", "everyone", "everything", "example", "except", "exist", "expect", "experience",
        "explain", "export", "eye",
        "face", "fact", "fail", "fall", "family", "far", "fast", "father", "feature", "february",
        "feel", "few", "field", "fight", "figure", "file", "fill", "final", "find", "fine",
        "finish", "fire", "first", "fish", "five", "fix", "floor", "flow", "focus", "follow",
        "font", "food", "foot", "footer", "for", "force", "form", "format", "forward", "found",
        "four", "frame", "free", "friday", "friend", "from", "front", "full", "function", "future",
        "game", "garden", "general", "get", "girl", "give", "glass", "go", "goal", "god",
        "good", "got", "government", "great", "green", "ground", "group", "grow", "guess", "guide",
        "had", "hair", "half", "hand", "handle", "happen", "happy", "hard", "has", "have",
        "he", "head", "header", "health", "hear", "heart", "heat", "heavy", "hello", "help",
        "her", "here", "herself", "hi", "high", "him", "himself", "his", "history", "hit",
        "hold", "home", "hope", "horse", "hot", "hotel", "hour", "house", "how", "however",
        "huge", "human", "hundred", "husband",
        "i", "idea", "if", "image", "import", "important", "in", "include", "increase", "index",
        "indicate", "info", "information", "input", "insert", "inside", "instead", "interest", "into", "is",
        "issue", "it", "item", "its", "itself",
        "january", "job", "join", "july", "june", "just",
        "keep", "key", "kid", "kill", "kind", "king", "kitchen", "know", "knowledge",
        "land", "language", "large", "last", "late", "later", "laugh", "law", "lay", "layout",
        "lead", "learn", "least", "leave", "left", "leg", "less", "let", "letter", "level",
        "lie", "life", "light", "like", "line", "link", "list", "listen", "little", "live",
        "load", "local", "lock", "log", "long", "look", "lose", "loss", "lot", "love",
        "low",
        "machine", "made", "mail", "main", "major", "make", "man", "manage", "manager", "many",
        "map", "march", "margin", "mark", "market", "match", "material", "matter", "may", "maybe",
        "me", "mean", "measure", "media", "medical", "meet", "meeting", "member", "memory", "men",
        "menu", "merge", "message", "method", "middle", "might", "mile", "million", "mind", "mine",
        "minute", "miss", "mode", "model", "modern", "moment", "monday", "money", "month", "more",
        "morning", "most", "mother", "motion", "mouse", "mouth", "move", "movie", "much", "music",
        "must", "my", "myself",
        "name", "nation", "natural", "nature", "near", "necessary", "need", "never", "new", "news",
        "next", "nice", "night", "nine", "no", "none", "nor", "normal", "north", "not",
        "note", "nothing", "notice", "november", "now", "number",
        "object", "october", "of", "off", "offer", "office", "often", "oh", "oil", "ok",
        "old", "on", "once", "one", "only", "open", "operation", "option", "or", "order",
        "other", "our", "out", "outside", "over", "own",
        "page", "pain", "paint", "pair", "paper", "paragraph", "parent", "part", "particular", "party",
        "pass", "past", "path", "pattern", "pay", "peace", "people", "per", "percent", "perfect",
        "perhaps", "period", "person", "personal", "phone", "photo", "pick", "picture", "piece", "place",
        "plan", "plant", "play", "please", "plus", "point", "police", "policy", "poor", "popular",
        "position", "possible", "post", "power", "practice", "prepare", "present", "press", "pretty", "price",
        "print", "private", "probably", "problem", "process", "produce", "product", "program", "project", "property",
        "protect", "prove", "provide", "public", "pull", "purpose", "push", "put",
        "quality", "question", "quick", "quite",
        "race", "radio", "raise", "range", "rate", "rather", "reach", "read", "ready", "real",
        "really", "reason", "receive", "recent", "record", "red", "reduce", "refer", "region", "relate",
        "remember", "remove", "replace", "report", "represent", "require", "research", "resource", "respect", "respond",
        "rest", "result", "return", "review", "ribbon", "rich", "right", "ring", "rise", "risk",
        "road", "rock", "role", "room", "row", "rule", "run",
        "safe", "said", "same", "sample", "saturday", "save", "saw", "say", "scale", "scene",
        "school", "science", "screen", "sea", "search", "season", "seat", "second", "section", "security",
        "see", "seem", "select", "selection", "self", "sell", "send", "sense", "sentence", "separate",
        "september", "series", "serious", "serve", "service", "set", "setting", "seven", "several", "shake",
        "shall", "shape", "share", "she", "sheet", "ship", "short", "should", "shoulder", "show",
        "side", "sign", "simple", "since", "sing", "single", "sister", "sit", "site", "six",
        "size", "skill", "skin", "sleep", "slide", "small", "smile", "so", "social", "software",
        "some", "someone", "something", "sometimes", "son", "song", "soon", "sort", "sound", "source",
        "south", "space", "speak", "special", "specific", "spell", "spend", "split", "sport", "spring",
        "square", "staff", "stage", "stand", "standard", "star", "start", "state", "statement", "station",
        "status", "stay", "step", "still", "stock", "stop", "store", "story", "street", "strong",
        "structure", "student", "study", "stuff", "style", "subject", "success", "such", "suddenly", "suggest",
        "summer", "sun", "sunday", "support", "sure", "surface", "switch", "symbol", "system",
        "table", "take", "talk", "task", "tax", "teach", "teacher", "team", "technology", "tell",
        "template", "ten", "term", "test", "text", "than", "thank", "that", "the", "their",
        "them", "themselves", "then", "there", "these", "they", "thing", "think", "third", "this",
        "those", "though", "thought", "thousand", "three", "through", "throw", "thursday", "thus", "time",
        "title", "to", "today", "together", "told", "tomorrow", "tone", "too", "took", "tool",
        "top", "total", "touch", "toward", "town", "track", "trade", "train", "tree", "trial",
        "trip", "true", "truth", "try", "tuesday", "turn", "two", "type",
        "under", "understand", "undo", "unit", "until", "up", "update", "upon", "us", "use",
        "user", "usually",
        "value", "various", "very", "view", "village", "visit", "voice",
        "wait", "walk", "wall", "want", "war", "warm", "was", "watch", "water", "way",
        "we", "wear", "weather", "web", "wednesday", "week", "weight", "well", "went", "were",
        "west", "what", "whatever", "when", "where", "whether", "which", "while", "white", "who",
        "whole", "whom", "whose", "why", "wide", "wife", "will", "win", "wind", "window",
        "winter", "wish", "with", "within", "without", "woman", "women", "wonder", "word", "work",
        "worker", "world", "worry", "would", "write", "writer", "writing", "written", "wrong",
        "year", "yellow", "yes", "yesterday", "yet", "you", "young", "your", "yourself", "zero", "zoom"
    };
    return dict;
}

bool matchEnglishWithInflection(const QSet<QString> &dict, const QString &lower) {
    if (dict.contains(lower)) return true;
    const qsizetype n = lower.size();
    if (n > 3 && lower.endsWith(QLatin1Char('s')) && dict.contains(lower.left(n - 1))) return true;
    if (n > 4 && lower.endsWith(QStringLiteral("es")) && dict.contains(lower.left(n - 2))) return true;
    if (n > 4 && lower.endsWith(QStringLiteral("ed"))) {
        if (dict.contains(lower.left(n - 2)) || dict.contains(lower.left(n - 1))) return true;
    }
    if (n > 5 && lower.endsWith(QStringLiteral("ing"))) {
        const QString stem = lower.left(n - 3);
        if (dict.contains(stem) || dict.contains(stem + QLatin1Char('e'))) return true;
    }
    if (n > 4 && lower.endsWith(QStringLiteral("ly")) && dict.contains(lower.left(n - 2))) return true;
    if (n > 4 && lower.endsWith(QStringLiteral("er")) && (dict.contains(lower.left(n - 2)) || dict.contains(lower.left(n - 1)))) return true;
    if (n > 5 && lower.endsWith(QStringLiteral("ies")) && dict.contains(lower.left(n - 3) + QLatin1Char('y'))) return true;
    return false;
}

int editDistance(const QString &a, const QString &b) {
    const qsizetype m = a.size(), n = b.size();
    QList<int> prev(n + 1), cur(n + 1);
    for (qsizetype j = 0; j <= n; ++j) prev[j] = int(j);
    for (qsizetype i = 1; i <= m; ++i) {
        cur[0] = int(i);
        for (qsizetype j = 1; j <= n; ++j) {
            const int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost});
        }
        prev.swap(cur);
    }
    return prev[n];
}

} // namespace

SpellChecker::SpellChecker() : englishWords_(builtInEnglishDictionary()) {}

void SpellChecker::addWord(const QString &word) {
    const QString w = word.normalized(QString::NormalizationForm_C).trimmed().toLower();
    if (!w.isEmpty()) userWords_.insert(w);
}

void SpellChecker::ignoreWord(const QString &word) {
    const QString w = word.normalized(QString::NormalizationForm_C).trimmed().toLower();
    if (!w.isEmpty()) ignoredWords_.insert(w);
}

bool SpellChecker::isVietnameseSyllableValid(const QString &word) const {
    const QString w = word.normalized(QString::NormalizationForm_C).toLower();
    if (w.isEmpty() || w.size() > 7) return false;

    QString base;
    base.reserve(w.size());
    Tone tone = ToneNone;
    int toneCount = 0;

    for (const QChar ch : w) {
        if (!ch.isLetter()) return false;
        const auto d = decomposeVnChar(ch);
        if (d.tone != ToneNone) {
            tone = d.tone;
            ++toneCount;
        }
        base.append(d.base);
    }
    if (toneCount > 1) return false;

    static const QStringList kOnsets = {
        QStringLiteral("ngh"), QStringLiteral("ng"), QStringLiteral("nh"), QStringLiteral("ch"),
        QStringLiteral("gh"),  QStringLiteral("gi"), QStringLiteral("kh"), QStringLiteral("ph"),
        QStringLiteral("qu"),  QStringLiteral("th"), QStringLiteral("tr"),
        QStringLiteral("b"),   QStringLiteral("c"),  QStringLiteral("d"),  QStringLiteral("đ"),
        QStringLiteral("g"),   QStringLiteral("h"),  QStringLiteral("k"),  QStringLiteral("l"),
        QStringLiteral("m"),   QStringLiteral("n"),  QStringLiteral("p"),  QStringLiteral("r"),
        QStringLiteral("s"),   QStringLiteral("t"),  QStringLiteral("v"),  QStringLiteral("x")
    };

    QString onset;
    QString rhyme = base;
    for (const QString &on : kOnsets) {
        if (base.startsWith(on)) {
            if (on == QStringLiteral("gi") && base.size() == 2) {
                // "gi" alone is not a syllable; "gì" has rhyme "i" with onset "g" (handled below if needed)
                continue;
            }
            onset = on;
            rhyme = base.mid(on.size());
            break;
        }
    }

    // Special case: "gì" -> onset "gi", rhyme "i" (represented as "gi" + "" -> treat as onset "g" + "i" or "gi" + "i")
    if (base == QStringLiteral("gi")) {
        onset = QStringLiteral("gi");
        rhyme = QStringLiteral("i");
    }

    if (rhyme.isEmpty() || !validVnRhymes().contains(rhyme)) return false;

    // Onset-rhyme spelling rules in Vietnamese
    const QChar v0 = rhyme.at(0);
    const bool frontVowel = (v0 == u'e' || v0 == u'ê' || v0 == u'i');
    if (onset == QStringLiteral("k") && !(frontVowel || v0 == u'y')) return false;
    if ((onset == QStringLiteral("gh") || onset == QStringLiteral("ngh")) && !frontVowel) return false;
    if (onset == QStringLiteral("c") && (frontVowel || v0 == u'y')) return false;
    if ((onset == QStringLiteral("g") || onset == QStringLiteral("ng")) && frontVowel) return false;

    // Tone-coda compatibility: checked syllables ending in c, ch, p, t only allow ToneSac or ToneNang
    const bool isChecked = rhyme.endsWith(QLatin1Char('c')) || rhyme.endsWith(QStringLiteral("ch")) ||
                           rhyme.endsWith(QLatin1Char('p')) || rhyme.endsWith(QLatin1Char('t'));
    if (isChecked && tone != ToneSac && tone != ToneNang) return false;

    return true;
}

bool SpellChecker::isCorrect(const QString &word) const {
    const QString trimmed = word.normalized(QString::NormalizationForm_C).trimmed();
    if (trimmed.size() <= 1) return true;

    // Skip numbers, acronyms (all uppercase), or words containing digits
    bool allUpper = true;
    for (const QChar c : trimmed) {
        if (c.isDigit()) return true;
        if (c.isLetter() && !c.isUpper()) allUpper = false;
    }
    if (allUpper && trimmed.size() <= 6) return true;

    const QString lower = trimmed.toLower();
    if (userWords_.contains(lower) || ignoredWords_.contains(lower)) return true;

    if (hasVietnameseDiacritic(lower)) {
        return isVietnameseSyllableValid(lower);
    }

    if (matchEnglishWithInflection(englishWords_, lower)) return true;
    if (isVietnameseSyllableValid(lower)) return true;

    return false;
}

QStringList SpellChecker::suggestions(const QString &word, int maxSuggestions) const {
    const QString lower = word.normalized(QString::NormalizationForm_C).trimmed().toLower();
    if (lower.isEmpty()) return {};

    struct Cand { QString word; int dist; };
    QList<Cand> cands;

    if (!hasVietnameseDiacritic(lower)) {
        for (const QString &dictWord : englishWords_) {
            if (qAbs(dictWord.size() - lower.size()) > 2) continue;
            const int d = editDistance(lower, dictWord);
            if (d <= 2) cands.append({dictWord, d});
        }
    }

    std::sort(cands.begin(), cands.end(), [](const Cand &a, const Cand &b) {
        return a.dist != b.dist ? a.dist < b.dist : a.word < b.word;
    });

    QStringList out;
    for (const auto &c : cands) {
        if (!out.contains(c.word)) out.append(c.word);
        if (out.size() >= maxSuggestions) break;
    }
    return out;
}

QStringList SpellChecker::extractWords(const QString &text, QList<QPair<int, int>> *spans) {
    static const QRegularExpression re(QStringLiteral("\\p{L}+(?:['’]\\p{L}+)?"), QRegularExpression::UseUnicodePropertiesOption);
    QStringList words;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        words.append(m.captured(0));
        if (spans) spans->append({int(m.capturedStart(0)), int(m.capturedLength(0))});
    }
    return words;
}

SpellHighlighter::SpellHighlighter(QTextDocument *document, const SpellChecker *checker)
    : QSyntaxHighlighter(document), checker_(checker) {}

void SpellHighlighter::setEnabled(bool enabled) {
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    rehighlight();
}

void SpellHighlighter::highlightBlock(const QString &text) {
    if (!enabled_ || !checker_) return;
    QList<QPair<int, int>> spans;
    const QStringList words = SpellChecker::extractWords(text, &spans);
    QTextCharFormat fmt;
    fmt.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
    fmt.setUnderlineColor(Qt::red);

    for (int i = 0; i < words.size(); ++i) {
        if (!checker_->isCorrect(words[i])) {
            setFormat(spans[i].first, spans[i].second, fmt);
        }
    }
}

void showSpellCheckDialog(QWidget *parent, QTextEdit *editor, SpellChecker &checker) {
    if (!editor) return;
    struct Misspelling { int start, len; QString word; };
    auto findNext = [&]() -> Misspelling {
        const QString plain = editor->toPlainText();
        QList<QPair<int, int>> spans;
        const QStringList words = SpellChecker::extractWords(plain, &spans);
        for (int i = 0; i < words.size(); ++i) {
            if (!checker.isCorrect(words[i])) {
                return {spans[i].first, spans[i].second, words[i]};
            }
        }
        return {-1, 0, {}};
    };

    Misspelling current = findNext();
    if (current.start < 0) {
        QMessageBox::information(parent, QObject::tr("Kiểm tra chính tả"), QObject::tr("Không phát hiện lỗi chính tả."));
        return;
    }

    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("spellCheckDialog"));
    dialog.setWindowTitle(QObject::tr("Kiểm tra chính tả (Tiếng Việt & EN)"));
    auto layout = new QVBoxLayout(&dialog);
    auto wordLabel = new QLabel(&dialog);
    layout->addWidget(wordLabel);
    auto sugList = new QListWidget(&dialog);
    layout->addWidget(sugList);

    auto buttons = new QHBoxLayout;
    auto btnReplace = new QPushButton(QObject::tr("Thay thế"), &dialog);
    auto btnIgnore = new QPushButton(QObject::tr("Bỏ qua"), &dialog);
    auto btnAdd = new QPushButton(QObject::tr("Thêm vào từ điển"), &dialog);
    auto btnClose = new QPushButton(QObject::tr("Đóng"), &dialog);
    for (auto b : {btnReplace, btnIgnore, btnAdd, btnClose}) buttons->addWidget(b);
    layout->addLayout(buttons);

    const auto loadCurrent = [&]() -> bool {
        current = findNext();
        if (current.start < 0) {
            QMessageBox::information(&dialog, QObject::tr("Kiểm tra chính tả"), QObject::tr("Đã hoàn tất kiểm tra chính tả."));
            dialog.accept();
            return false;
        }
        QTextCursor c(editor->document());
        c.setPosition(current.start);
        c.setPosition(current.start + current.len, QTextCursor::KeepAnchor);
        editor->setTextCursor(c);
        wordLabel->setText(QObject::tr("Từ nghi ngờ: <b>%1</b>").arg(current.word.toHtmlEscaped()));
        sugList->clear();
        const QStringList sugs = checker.suggestions(current.word);
        sugList->addItems(sugs);
        if (!sugs.isEmpty()) sugList->setCurrentRow(0);
        btnReplace->setEnabled(!sugs.isEmpty());
        return true;
    };

    QObject::connect(btnReplace, &QPushButton::clicked, &dialog, [&] {
        auto *item = sugList->currentItem();
        if (!item) return;
        QTextCursor c(editor->document());
        c.setPosition(current.start);
        c.setPosition(current.start + current.len, QTextCursor::KeepAnchor);
        c.insertText(item->text());
        loadCurrent();
    });
    QObject::connect(btnIgnore, &QPushButton::clicked, &dialog, [&] {
        checker.ignoreWord(current.word);
        loadCurrent();
    });
    QObject::connect(btnAdd, &QPushButton::clicked, &dialog, [&] {
        checker.addWord(current.word);
        loadCurrent();
    });
    QObject::connect(btnClose, &QPushButton::clicked, &dialog, &QDialog::accept);

    if (loadCurrent()) dialog.exec();
}

} // namespace Simhi::Word
