// Ce que chaque fonction native du jeu prend et laisse sur la pile, mesuré dans notre exécutable (0x004676C8 les crée dans cet ordre).
// Une chaîne par classe, deux lettres par fonction : cases prises, cases laissées ; la seconde en capitale si la fonction peut attendre.
// Contrôle : 23 335 fonctions de scripts sur 23 345 gardent alors la même hauteur de pile par tous leurs chemins.
static const char* const PILE_NATIVES[] = {
    "iagbebdagabakaebgbcaabbababababaeabababaaaaafacabababaeacacabBdBbBbaeaaAaacBcacaaaaabaabeaaaeahbbbbabbcbabbbgb"
    "abababbbbbdbbbabcbfbebbbabgdaabAbababababaaabAbabagbgbbabababababababaeababababaaabbbbbbbahbdddbgbbbdbddbbbbcb"
    "bbeaaacabbbbbbabbbfaadadbbabbbbbbbbbbbadbdababbbddeabbcbbbabababcbabbaaaabbbebbbbbdbabaaaaaaaacadacacacabaaaba"
    "gbeaddbAbAcababAcababbaabbcbaabadaaababadacacadaeacababacacabababababababababababababacacacaaabbbafbbaaaaababa"
    "abbababaaababababaabcababacaababaaebababababababababababaaabhabababababababababababababaaaeBcaaaaababbbbbbaaaa"
    "dababababababaaababaaaaaaabaaabaaacaaAbAcA",
    "",
    "",
    "bbcbcacbbabbcbdacbfadbdbcaeacbcbcbbbbbcbbbcbcbebgabbbbcaeacacbebbbbacbbacbfadadacababbbb",
    "ba",
    "",
    "cacacacadacadadagababbbacacadadaiadaiaeacacacabacahabadaiadaiadBbbgacafafaiabdeabbbabababababababacabagabacabd"
    "dbcbbbbbbbbdcbcbcdbbfAbbbbcbbbbabbbdbdbbbbbdbdbdcbcbbbcabbbbbaeabalahabaeafadafacbcbdafabbbababbbbcadababacbeb"
    "caebcabaeaeaeagadaeacajacahadadafacacacacacacacacacaeaeacaeaeacacacacacaeacaeacababadagadadAgAfAgAjAdAfAfAhAbb",
    "cabdbabdcbcabb",
    "dbgbdd",
    "cacacacacaeacaca",
    "bb",
    "bbfa",
    "dBcabdbdbdbdeaea",
    "bdbd",
    "bd",
    "bdbdbd",
    "cabdbacbcaeddabb",
    "",
    "eadababacacadafacacacacacacacaiaeabahbgbibcbcacaeafafacaca",
    "",
    "cbbbbb",
    "ca",
    "cabababa",
    "dacadabbbbbbbbcAfacacacacacacacacacacA",
    "cb",
    "",
    "bbcacaca",
    "bbbbbb",
    "bbbbbbbbbbbbcbbbbbbbbacaca",
    "cabacbbb",
    "babababbbabacabababacababa",
    "cbbdbbbbcacaeacacaca",
    "dbdbgbedgdgdedgbaadbdbdb",
    "eabdbacdfabb",
    "dddd",
};
