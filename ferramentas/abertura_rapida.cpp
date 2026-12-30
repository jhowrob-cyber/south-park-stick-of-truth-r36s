// Troca de WildcardMatcher::Match (ReXGlue 0.16.1): mesma resposta, sem pedir memoria.
typedef unsigned long long u64; typedef unsigned char u8;
#if defined(WIN)
struct Texto { union { char dentro[16]; const char* fora; }; u64 n, cabe; };
struct Vista { const char* p; u64 n; };
#define LETRAS(t) ((t)->cabe >= 16 ? (t)->fora : (t)->dentro)
#define ARGS const Texto* t, const Vista* v
#define NOME v->p
#define TAM v->n
#else
struct Texto { const char* p; u64 n; };
#define LETRAS(t) ((t)->p)
// No libstdc++ a string_view guarda primeiro o tamanho e depois o texto.
#define ARGS const Texto* t, u64 nn, const char* np
#define NOME np
#define TAM nn
#endif
static inline u8 baixa(u8 c) { return (u8)(c - 'A') < 26 ? c + 32 : c; }
static inline bool curinga(u8 c) { return c == '*' || c == '<' || c == '>' || c == '?' || c == '"'; }
#define N 40
extern "C" bool Compara(ARGS) {
  const u64 np_ = t->n; const u8* p = (const u8*)LETRAS(t); const u8* s = (const u8*)NOME; const u64 ns = TAM;
  if (!np_) return true;
  // Ate o primeiro curinga as letras tem de ser iguais.
  u64 i = 0;
  while (i < np_ && !curinga(p[i])) {
    if (i >= ns || baixa(p[i]) != baixa(s[i])) {
      // Um curinga adiante nao salva: a letra ja nao bate.
      return false;
    }
    ++i;
  }
  if (i == np_) return ns == np_;
  if (np_ >= N * 8) return false;
  u64 ponto = ~0ull;
  for (u64 k = ns; k-- > 0;) if (s[k] == '.') { ponto = k; break; }
  u8 a[N], b[N];
  for (u64 k = 0; k < N; ++k) a[k] = 0;
#define TEM(x, k) ((x)[(k) >> 3] >> ((k) & 7) & 1)
#define POE(x, k) (x)[(k) >> 3] |= (u8)(1 << ((k) & 7))
  POE(a, i);
  for (u64 n = i;; ++n) {
    const bool fim = n == ns; const u8 c = fim ? 0 : s[n];
    for (u64 k = 0; k < np_; ++k) {
      const u8 q = p[k];
      if (TEM(a, k) && (q == '*' || q == '<' || (q == '>' && (fim || c == '.')) || (q == '"' && fim))) POE(a, k + 1);
    }
    if (fim) return TEM(a, np_);
    for (u64 k = 0; k < N; ++k) b[k] = 0;
    for (u64 k = 0; k < np_; ++k) {
      if (!TEM(a, k)) continue;
      const u8 q = p[k];
      if (q == '*') POE(b, k);
      else if (q == '<') { if (c != '.' || n != ponto) POE(b, k); }
      else if (q == '?') POE(b, k + 1);
      else if (q == '>') { if (c != '.') POE(b, k + 1); }
      else if (q == '"') { if (c == '.') POE(b, k + 1); }
      else if (baixa(q) == baixa(c)) POE(b, k + 1);
    }
    for (u64 k = 0; k < N; ++k) a[k] = b[k];
  }
}
