.pragma library

// Ignore optional vowel points and join controls in the search key only.
// Keep vowel signs in Indic and Thai text. NFKD also lets partial Hangul match.
function plain(text) {
    return String(text).normalize("NFKD").toLowerCase()
        .replace(/[\u0300-\u036f\u200c\u200d\u2060]/g, "")
        .replace(/[\u0591-\u05bd\u05bf\u05c1\u05c2\u05c4\u05c5\u05c7]/g, "")
        .replace(/[\u0640\u064b-\u065f\u0670]/g, "")
        .replace(/ı/g, "i").replace(/đ/g, "d").replace(/ł/g, "l")
        .replace(/ø/g, "o").replace(/æ/g, "ae").replace(/ς/g, "σ");
}

// Keep a time range, filename or shortcut together inside a right-to-left
// sentence. First Strong Isolate lets the value use its own direction.
function isolate(value) {
    return Qt.application.layoutDirection === Qt.RightToLeft ? "\u2068" + value + "\u2069" : value;
}

function signed(value, digits) {
    return isolate((value > 0 ? "+" : "") + Number(value).toLocaleString(Qt.locale(), 'f', digits));
}

// Timecodes always show hours: 00:04:07.
function time(seconds) {
    var s = isFinite(seconds) && seconds > 0 ? Math.floor(seconds) : 0;
    return pad(Math.floor(s / 3600)) + ":" + pad(Math.floor(s / 60) % 60) + ":" + pad(s % 60);
}

// With milliseconds, for frame stepping.
function precise(seconds) {
    var value = isFinite(seconds) && seconds > 0 ? seconds : 0;
    var total = Math.round(value * 1000);
    var ms = total % 1000;
    return time(total / 1000) + "." + (ms < 10 ? "00" : ms < 100 ? "0" : "") + ms;
}

function pad(n) {
    return n < 10 ? "0" + n : "" + n;
}

function fileName(path) {
    var s = String(path);
    var slash = s.lastIndexOf("/");
    return slash >= 0 && slash < s.length - 1 ? s.substring(slash + 1) : s;
}

// mpv reads the aspect override back as a number, including -2 for Original.
function aspect(value) {
    if (!(value > 0))
        return "no";
    return ({ "1.778": "16:9", "1.333": "4:3", "1.600": "16:10", "1.850": "1.85:1", "2.350": "2.35:1" })[Number(value).toFixed(3)]
           || Number(value).toFixed(2);
}

// A track as people say it: its title, and its language in that language
// ("日本語", "Русский") rather than a code. "Track 3" when it has neither.
function trackLabel(track, fallback, translator) {
    var lang = track.lang || "";
    // A bare code names the language, not a country's variety of it.
    var native = lang === "en" || lang === "eng" ? "English" : lang !== "" ? Qt.locale(lang).nativeLanguageName : "";
    if (native === "" || native === "C")
        native = translator.languageName(lang) || lang;
    else
        native = native.charAt(0).toUpperCase() + native.slice(1);
    var title = track.title && track.title !== lang ? track.title : "";
    var parts = [title, title.indexOf(native) >= 0 ? "" : native].filter(function (part) { return part; });
    return parts.length > 0 ? parts.join(" · ") : fallback;
}
