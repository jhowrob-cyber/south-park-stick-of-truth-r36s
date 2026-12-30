// Gerado por faz_tarefas.py: cronometro das tarefas da parte principal do jogo (SP_TAREFAS=1).
#include <rex/ppc/hook.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#if defined(__linux__)
#include <ctime>
#endif

namespace {
constexpr int kTarefas = 71;
struct Tarefa {
  const char* nome;
  long long ns = 0;
  unsigned vezes = 0;
};
Tarefa g_tarefas[kTarefas] = {
    {"Time Dilation"},
    {"Chunk Finalization"},
    {"Scene_Graph::update"},
    {"Save_Load::update"},
    {"Render  Post Sim Scene Buffer Dispatch"},
    {"Process Input Events"},
    {"Console::update"},
    {"Net::receive"},
    {"Online::Engine::receive"},
    {"Network::update"},
    {"Online::Engine::update"},
    {"Game::update"},
    {"Gameplay_Metrics_Manager::update"},
    {"Scene_Graph::fixup_actor_lists"},
    {"Game::pre_simulation_update"},
    {"Animation::update"},
    {"Actor::update_animation_to_pathing"},
    {"Actor::update_collision"},
    {"Actor::update_proxy_collision_to_pathing"},
    {"Pathing::update"},
    {"Actor::update_actor_desired_postion_and_orientation"},
    {"Actor::update_movement"},
    {"Game::post_simulation_update"},
    {"Cursor::update"},
    {"Net::send"},
    {"Online::Engine::send"},
    {"Camera::update"},
    {"Audio::update"},
    {"Movie_Player::update"},
    {"Vocalization::update"},
    {"FX::game_thread_update"},
    {"Screen_Effects::update"},
    {"Scene_Graph::render"},
    {"Game_Object Events"},
    {"Game_Object::Manager"},
    {"Active_State_Manager"},
    {"Timeline::Manager::Update"},
    {"Game::State::update"},
    {"Front_End::update"},
    {"Input_Actions::update"},
    {"Player::update_control"},
    {"NY_Encounter_Manager::update"},
    {"Game_Component::Manager::update"},
    {"NY_Trigger_Manager::update"},
    {"NY_Lip_Sync_Manager::update"},
    {"NY_AUC_Manager::update"},
    {"NY_LSS_Manager::update"},
    {"update_audio_listener_position"},
    {"Chatter::update"},
    {"Dialogue::Manager::update"},
    {"Showtime::Manager::update"},
    {"Field_Tools::update"},
    {"NY_Fanfare_Manager::update"},
    {"Game::Party::update"},
    {"Online::Game::update"},
    {"Dlc_Manager::update"},
    {"NY_Tint_Manager::update"},
    {"GUI::update"},
    {"NY_Level_Manager::update"},
    {"AI::Blackboard::update"},
    {"Pawn::update"},
    {"Reflex_Widget::update"},
    {"Player PRE SIM"},
    {"Gibs_Manager::pre_simulation_update"},
    {"Player::post_simulation_update"},
    {"Gibs_Manager::post_simulation_update"},
    {"Components::post_update"},
    {"  filme da interface"},
    {"  fila da interface"},
    {"  desenho do filme"},
    {"TOTAL da atualizacao"},
};
// Tempo de processador desta thread: esperas e outras threads nao contam.
long long AgoraNs() {
#if defined(__linux__)
  timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return t.tv_sec * 1000000000LL + t.tv_nsec;
#else
  return std::chrono::steady_clock::now().time_since_epoch().count();
#endif
}
void Mostra() {
  using Relogio = std::chrono::steady_clock;
  static Relogio::time_point antes = Relogio::now();
  const auto agora = Relogio::now();
  const double s = std::chrono::duration<double>(agora - antes).count();
  if (s < 10) return;
  antes = agora;
  int ordem[kTarefas];
  for (int i = 0; i < kTarefas; ++i) ordem[i] = i;
  std::sort(ordem, ordem + kTarefas, [](int a, int b) { return g_tarefas[a].ns > g_tarefas[b].ns; });
  const unsigned n = std::max(1u, g_tarefas[kTarefas - 1].vezes);
  std::string l;
  for (int k = 0; k < 14; ++k) {
    const Tarefa& t = g_tarefas[ordem[k]];
    char b[120];
    std::snprintf(b, sizeof b, "; %s %.2f/%.1f", t.nome, t.ns / 1e6 / n, double(t.vezes) / n);
    l += b;
  }
  std::printf("[r36s] tarefas do jogo em %.0f s, %u atualizacoes (ms/vezes em cada)%s\n", s, n, l.c_str());
  std::fflush(stdout);
  for (auto& t : g_tarefas) t.ns = 0, t.vezes = 0;
}
bool Liga() {
  static const bool v = std::getenv("SP_TAREFAS") && std::atoi(std::getenv("SP_TAREFAS"));
  return v;
}
struct Conta {
  const int i;
  const long long t0 = Liga() ? AgoraNs() : 0;
  ~Conta() {
    if (!t0) return;
    g_tarefas[i].ns += AgoraNs() - t0;
    ++g_tarefas[i].vezes;
    if (i == kTarefas - 1) Mostra();
  }
};
}  // namespace

#define SP_TAREFA(i, f)            \
  REX_EXTERN(__imp__##f);          \
  REX_HOOK_RAW(f) {                \
    const Conta c{i};              \
    __imp__##f(ctx, base);         \
  }
SP_TAREFA(0, sub_823EE978)
SP_TAREFA(1, sub_82329918)
SP_TAREFA(2, sub_82344058)
SP_TAREFA(3, sub_8231DA40)
SP_TAREFA(4, sub_82333220)
SP_TAREFA(5, sub_823861D8)
SP_TAREFA(6, sub_82316CC8)
SP_TAREFA(7, sub_823507F0)
SP_TAREFA(8, sub_823C41F8)
SP_TAREFA(9, sub_82350808)
SP_TAREFA(10, sub_823C4220)
SP_TAREFA(11, sub_825088A0)
SP_TAREFA(12, sub_823ED9A8)
SP_TAREFA(13, sub_82344580)
SP_TAREFA(14, sub_82508790)
SP_TAREFA(15, sub_829C1610)
SP_TAREFA(16, sub_82368C38)
SP_TAREFA(17, sub_823689B8)
SP_TAREFA(18, sub_82368E30)
SP_TAREFA(19, sub_8232E350)
SP_TAREFA(20, sub_82369030)
SP_TAREFA(21, sub_82368AF0)
SP_TAREFA(22, sub_825087A0)
SP_TAREFA(23, sub_823C4C68)
SP_TAREFA(24, sub_823507E0)
SP_TAREFA(25, sub_823C41D0)
SP_TAREFA(26, sub_8233D678)
SP_TAREFA(27, sub_82328478)
SP_TAREFA(28, sub_823884D8)
SP_TAREFA(29, sub_823C3D10)
SP_TAREFA(30, sub_82361AB8)
SP_TAREFA(31, sub_823C22C8)
SP_TAREFA(32, sub_82319BC8)
SP_TAREFA(33, sub_82416880)
SP_TAREFA(34, sub_823ED7E8)
SP_TAREFA(35, sub_823E3460)
SP_TAREFA(36, sub_8240C4C0)
SP_TAREFA(37, sub_824E2810)
SP_TAREFA(38, sub_821D79A8)
SP_TAREFA(39, sub_82C80D48)
SP_TAREFA(40, sub_8250AF70)
SP_TAREFA(41, sub_825852E8)
SP_TAREFA(42, sub_823DB488)
SP_TAREFA(43, sub_825B4960)
SP_TAREFA(44, sub_825B4828)
SP_TAREFA(45, sub_82591F48)
SP_TAREFA(46, sub_8253BC88)
SP_TAREFA(47, sub_825088F0)
SP_TAREFA(48, sub_824ADEE0)
SP_TAREFA(49, sub_824BA0E0)
SP_TAREFA(50, sub_82548048)
SP_TAREFA(51, sub_8251B8F0)
SP_TAREFA(52, sub_824F07E8)
SP_TAREFA(53, sub_82561C98)
SP_TAREFA(54, sub_8252AB98)
SP_TAREFA(55, sub_82413F20)
SP_TAREFA(56, sub_825B2B18)
SP_TAREFA(57, sub_823E5650)
SP_TAREFA(58, sub_825207D8)
SP_TAREFA(59, sub_824A10F0)
SP_TAREFA(60, sub_823F0340)
SP_TAREFA(61, sub_82483818)
SP_TAREFA(62, sub_8250B7E8)
SP_TAREFA(63, sub_82372308)
SP_TAREFA(64, sub_8250AD50)
SP_TAREFA(65, sub_823719C8)
SP_TAREFA(66, sub_823DAE40)
SP_TAREFA(67, sub_823D6A30)
SP_TAREFA(68, sub_823D8038)
SP_TAREFA(69, sub_823DF230)
SP_TAREFA(70, sub_82385A18)
