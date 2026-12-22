// Simula o D2RLoader: implementa os serviços usados pelo plugin, dirige o plugin
// como o jogo faria e confere o resultado. Também grava os desenhos em texto,
// para testes/desenhar.py transformar em imagem.
#include "../src/alvo.cpp"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

using D2RL::PluginContext;
constexpr float L = 1920, A = 1080;
constexpr float KTela = 28.8F, KMapa = 2.9F;

struct Unidade {
	D2RL::Lifecycle::UnitType tipo;
	uint32_t                  id, operar;
	Vec                       mundo;
};

struct Jogo {
	Vec                  jogador { 5000, 5000 };
	uint32_t             area = 2;
	uint64_t             partida = 1;
	bool                 mapaAberto = true, focoLimitado = false;
	Vec                  cursor;
	std::vector<Unidade> unidades;
	std::string          aviso, erro;
	std::ostringstream*  saida = nullptr;
	Vec                  ultimoAnel, ultimaPonta;
	int                  aneis = 0, triangulos = 0, invalidos = 0;
	std::vector<std::string> textos;
	std::vector<Vec>     pontosDaSeta;
	Area                 caixaDoTexto;
	Input::ActionCallback           acao = nullptr;
	Overlay::FrameListenerCallback  desenho = nullptr;
} J;

auto Iso(Vec d, float k) -> Vec { return { (d.x - d.y) * k, (d.x + d.y) * k * 0.5F }; }
auto TelaDe(Vec m) -> Vec { return Vec { L / 2, A * 0.46F } + Iso(m - J.jogador, KTela); }
auto MapaDe(Vec m) -> Vec { return Vec { L / 2, A / 2 } + Iso(m - J.jogador, KMapa); }
void Validar(std::initializer_list<float> v) { for (float f : v) if (!std::isfinite(f)) ++J.invalidos; }
void Cor(const Overlay::Color& c) {
	for (float f : { c.red, c.green, c.blue, c.alpha }) if (!(f >= 0 && f <= 1)) ++J.invalidos;
	if (J.saida) *J.saida << ' ' << c.red << ' ' << c.green << ' ' << c.blue << ' ' << c.alpha;
}

// --- serviço de overlay ---
auto WorldToScreen(const PluginContext*, const Overlay::WorldPosition* p, Overlay::Point* o, bool* v) noexcept -> Overlay::Result {
	const Vec m { p->x, p->y };
	*o = {}; *v = false;
	if (alvo::Tamanho(m - J.jogador) > 150) return Overlay::Result::Unavailable; // imita a falha de projeção ao longe
	const Vec t = TelaDe(m); *o = { t.x, t.y };
	*v = t.x >= 0 && t.x <= L && t.y >= 0 && t.y <= A;
	return Overlay::Result::Success;
}
auto WorldToAutomap(const PluginContext*, const Overlay::WorldPosition* p, Overlay::Point* o, bool* v) noexcept -> Overlay::Result {
	*o = {}; *v = false;
	if (!J.mapaAberto) return Overlay::Result::Success;
	const Vec t = MapaDe({ p->x, p->y }); *o = { t.x, t.y };
	*v = t.x >= 0 && t.x <= L && t.y >= 0 && t.y <= A;
	return Overlay::Result::Success;
}
auto AutomapInfoF(const PluginContext*, Overlay::AutomapInfo* i) noexcept -> Overlay::Result {
	i->shown = J.mapaAberto; i->rectangle = J.mapaAberto ? Overlay::Rect { 0, 0, L, A } : Overlay::Rect {};
	return Overlay::Result::Success;
}
auto Triangulos(const PluginContext*, Overlay::CanvasHandle, Overlay::ImageHandle, const Overlay::Vertex* v, uint32_t n, const uint16_t* i, uint32_t ni) noexcept -> Overlay::Result {
	for (uint32_t k = 0; k < ni; ++k) if (i[k] >= n) ++J.invalidos;
	++J.triangulos;
	if (J.saida) *J.saida << "T";
	for (uint32_t k = 0; k < 3; ++k) { Validar({ v[k].position.x, v[k].position.y }); if (J.saida) *J.saida << ' ' << v[k].position.x << ' ' << v[k].position.y; }
	Cor(v[0].color); if (J.saida) *J.saida << '\n';
	J.ultimaPonta = { v[0].position.x, v[0].position.y };
	for (int a = 0; a <= 8; ++a) for (int b = 0; a + b <= 8; ++b) {
		const float p = static_cast<float>(a) / 8, q = static_cast<float>(b) / 8, r = 1 - p - q;
		J.pontosDaSeta.push_back({ v[0].position.x * p + v[1].position.x * q + v[2].position.x * r, v[0].position.y * p + v[1].position.y * q + v[2].position.y * r });
	}
	return Overlay::Result::Success;
}
auto Circulo(const PluginContext*, Overlay::CanvasHandle, const Overlay::Point* c, float r, const Overlay::Color* cor, float e) noexcept -> Overlay::Result {
	Validar({ c->x, c->y, r, e }); if (r <= 0 || e <= 0) ++J.invalidos;
	++J.aneis; if (J.aneis <= 2) J.ultimoAnel = { c->x, c->y };
	if (J.saida) *J.saida << "C " << c->x << ' ' << c->y << ' ' << r << ' ' << e;
	Cor(*cor); if (J.saida) *J.saida << '\n';
	return Overlay::Result::Success;
}
auto Medir(const PluginContext*, const Overlay::MeasureTextRequest* p, Overlay::TextMetrics* m) noexcept -> Overlay::Result {
	m->width = p->textSize * 0.52F * static_cast<float>(p->textLength); m->height = p->textSize * 1.2F;
	return Overlay::Result::Success;
}
auto Escrever(const PluginContext*, const Overlay::TextRequest* p) noexcept -> Overlay::Result {
	Validar({ p->position.x, p->position.y });
	J.textos.emplace_back(p->text, p->textLength);
	J.caixaDoTexto = { p->position.x, p->position.y, p->position.x + p->textSize * 0.52F * static_cast<float>(p->textLength), p->position.y + p->textSize * 1.2F };
	if (J.saida) *J.saida << "X " << p->position.x << ' ' << p->position.y << ' ' << p->textSize;
	Cor(p->color); if (J.saida) *J.saida << ' ' << J.textos.back() << '\n';
	return Overlay::Result::Success;
}
auto RegistrarDesenho(const PluginContext*, const Overlay::FrameListenerRegistration* r, Overlay::ListenerHandle* h) noexcept -> Overlay::Result {
	if (r->structSize < Overlay::FrameListenerRegistrationRequiredSize || r->flags || r->reserved) return Overlay::Result::InvalidArgument;
	J.desenho = r->callback; *h = 1; return Overlay::Result::Success;
}

// --- unidades, mundo e entrada ---
auto LocalPlayer(const PluginContext*, D2RL::UnitHandle* h) noexcept -> Units::Result { *h = static_cast<D2RL::UnitHandle>(1); return Units::Result::Success; }
auto UnitInfoF(const PluginContext*, D2RL::UnitHandle, Units::UnitInfo* i) noexcept -> Units::Result {
	i->preciseX = static_cast<uint32_t>(J.jogador.x * 65536.0F); i->preciseY = static_cast<uint32_t>(J.jogador.y * 65536.0F);
	i->levelId = J.area; return Units::Result::Success;
}
auto Sessao(const PluginContext*, Units::SessionInfo* s) noexcept -> Units::Result { s->generation = J.partida; return J.partida ? Units::Result::Success : Units::Result::Unavailable; }
auto Handle(const PluginContext*, const D2RL::Lifecycle::UnitIdentity* i, D2RL::UnitHandle* h) noexcept -> Units::Result { *h = static_cast<D2RL::UnitHandle>(i->id); return Units::Result::Success; }
auto CadaUnidade(const PluginContext* c, const Units::UnitQuery* q, Units::UnitCallback f, void* d, uint32_t*) noexcept -> Units::Result {
	if (q->structSize < Units::UnitQueryRequiredSize || (q->radius == 0 && q->center != D2RL::InvalidUnitHandle)) return Units::Result::InvalidArgument;
	for (const auto& u : J.unidades) {
		if (q->kindMask && !(q->kindMask & (1U << static_cast<uint32_t>(u.tipo)))) continue;
		Units::UnitInfo i { .structSize = Units::UnitInfoSize }; i.identity = Units::Identity(u.tipo, u.id);
		i.x = static_cast<uint32_t>(u.mundo.x); i.y = static_cast<uint32_t>(u.mundo.y);
		if (f(c, &i, d) == Units::Visit::Stop) break;
	}
	return Units::Result::Success;
}
auto Objeto(const PluginContext*, D2RL::UnitHandle h, World::ObjectInfo* i) noexcept -> World::Result {
	for (const auto& u : J.unidades) if (static_cast<D2RL::UnitHandle>(u.id) == h) { i->operateFunction = u.operar; return World::Result::Success; }
	return World::Result::NotFound;
}
auto Estado(const PluginContext*, Input::InputState* s) noexcept -> Input::Result { s->pointerX = static_cast<int>(std::lround(J.cursor.x)); s->pointerY = static_cast<int>(std::lround(J.cursor.y)); return Input::Result::Success; }
auto RegistrarAcao(const PluginContext*, const Input::ActionRegistration* r, Input::ActionHandle* h) noexcept -> Input::Result { J.acao = r->callback; *h = 1; return Input::Result::Success; }

D2RL::OverlayService S_overlay {}; D2RL::UnitService S_unidades {}; D2RL::WorldService S_mundo {}; D2RL::InputService S_entrada {};
auto Consultar(const PluginContext*, D2RL::ServiceId id, uint32_t, const void** s) noexcept -> D2RL::ServiceQueryResult {
	switch (id) {
		case D2RL::ServiceId::Overlay: *s = &S_overlay; break;
		case D2RL::ServiceId::Unit:    *s = &S_unidades; break;
		case D2RL::ServiceId::World:   *s = &S_mundo; break;
		case D2RL::ServiceId::Input:   *s = &S_entrada; break;
		default: return D2RL::ServiceQueryResult::UnknownService;
	}
	return D2RL::ServiceQueryResult::Success;
}
void LogErro(const PluginContext*, const char* m) noexcept { J.erro = m; }
void LogInfo(const PluginContext*, const char*) noexcept {}

PluginContext Ctx {}; D2RL::PluginApi Api {};
int falhas = 0;
void Conferir(bool ok, const char* nome) { std::cout << (ok ? "ok     " : "FALHOU ") << nome << '\n'; falhas += !ok; }

auto Apertar(Vec cursor) -> Input::ActionResult {
	J.cursor = cursor;
	Input::ActionEvent e { .structSize = Input::ActionEventSize, .kind = Input::ActionEventKind::Pressed };
	return J.acao(&Ctx, &e, nullptr);
}
auto Quadro(float dt = 0.016F, std::ostringstream* saida = nullptr) -> Overlay::FrameResult {
	J.aneis = J.triangulos = 0; J.textos.clear(); J.pontosDaSeta.clear(); J.saida = saida;
	const Overlay::Frame q { .structSize = Overlay::FrameSize, .canvas = 1, .screenWidth = L, .screenHeight = A, .deltaTimeSeconds = dt, .defaultTextSize = 24 };
	const auto r = J.desenho(&Ctx, &q, nullptr); J.saida = nullptr; return r;
}
void Gravar(const char* nome) {
	std::ostringstream s; Quadro(3.0F); Quadro(0.35F, &s);
	std::ofstream f(nome);
	f << "J " << J.jogador.x << ' ' << J.jogador.y << ' ' << (g_alvo.ativo ? g_alvo.mundo.x : 0) << ' ' << (g_alvo.ativo ? g_alvo.mundo.y : 0) << ' ' << J.mapaAberto << '\n' << s.str();
}
auto Perto(Vec a, Vec b, float tol) -> bool { return alvo::Tamanho(a - b) <= tol; }

}

int main() {
	std::cout << std::unitbuf;
	S_overlay.serviceVersion = D2RL::OverlayService::AbiVersion; S_unidades.serviceVersion = D2RL::UnitService::AbiVersion;
	S_mundo.serviceVersion = D2RL::WorldService::AbiVersion; S_entrada.serviceVersion = D2RL::InputService::AbiVersion;
	S_overlay.serviceSize = D2RL::OverlayServiceSize;
	S_overlay.worldToScreen = WorldToScreen; S_overlay.worldToAutomap = WorldToAutomap; S_overlay.getAutomapInfo = AutomapInfoF;
	S_overlay.drawTriangles = Triangulos; S_overlay.drawCircle = Circulo; S_overlay.measureText = Medir; S_overlay.drawText = Escrever; S_overlay.registerFrameListener = RegistrarDesenho;
	S_unidades.serviceSize = sizeof(S_unidades);
	S_unidades.getLocalPlayer = LocalPlayer; S_unidades.getUnitInfo = UnitInfoF; S_unidades.getSessionInfo = Sessao; S_unidades.handleFromIdentity = Handle; S_unidades.forEachUnit = CadaUnidade;
	S_mundo.serviceSize = sizeof(S_mundo); S_mundo.getObjectInfo = Objeto;
	S_entrada.serviceSize = sizeof(S_entrada); S_entrada.registerAction = RegistrarAcao; S_entrada.getInputState = Estado;
	Api.apiSize = D2RL::PluginApiFullSize; Api.queryService = Consultar; Api.logError = LogErro; Api.logInfo = LogInfo;
	Ctx.contextSize = D2RL::PluginContextSize; Ctx.abiVersion = D2RL_PLUGIN_ABI_VERSION; Ctx.api = &Api;

	S_overlay.serviceSize = D2RL::OverlayServiceGetViewInfoFieldEnd;
	Conferir(!D2RLoaderLoadPlugin(&Ctx) && !J.erro.empty(), "loader antigo: recusa carregar e explica o motivo");
	S_overlay.serviceSize = D2RL::OverlayServiceSize;
	Conferir(D2RLoaderLoadPlugin(&Ctx) && J.acao && J.desenho, "carrega e registra a tecla e o desenho");
	if (!J.acao || !J.desenho) return 1;

	using UT = D2RL::Lifecycle::UnitType;
	J.unidades = { { UT::Object, 10, 23, { 5060, 4970 } }, { UT::Object, 11, 4, { 5030, 5040 } }, { UT::Tile, 12, 0, { 4900, 5080 } } };

	J.mapaAberto = false;
	Conferir(Apertar({ 900, 500 }) == Input::ActionResult::Ignored && !g_alvo.ativo, "mapa fechado: não trava nada");
	J.mapaAberto = true;

	const Vec livre { 5100, 5025 };
	Conferir(Apertar(MapaDe(livre)) == Input::ActionResult::Handled && g_alvo.ativo && g_alvo.tipo == Tipo::Ponto && Perto(g_alvo.mundo, livre, 0.5F), "trava um ponto qualquer do mapa na posição certa");

	Quadro();
	const Vec eu = TelaDe(J.jogador), esperado = TelaDe(livre) - eu, obtido = J.ultimaPonta - eu;
	const float cosseno = (esperado.x * obtido.x + esperado.y * obtido.y) / (alvo::Tamanho(esperado) * alvo::Tamanho(obtido));
	Conferir(J.triangulos == 4 && cosseno > 0.999F, "fora da tela: a seta aponta na direção certa");
	const auto naBorda = [](Vec p) {
		const Area b { L * 0.05F, A * 0.08F, L * 0.95F, A * 0.80F };
		const float falta = std::min({ std::fabs(p.x - b.esquerda), std::fabs(p.x - b.direita), std::fabs(p.y - b.topo), std::fabs(p.y - b.base) });
		return falta < 8 && p.x > 0 && p.x < L && p.y > 0 && p.y < A * 0.82F;
	};
	Conferir(naBorda(J.ultimaPonta), "fora da tela: a seta fica na borda, sem cobrir a barra de baixo");
	bool todas = true, semSobrepor = true, naJanela = true;
	const Alvo guardado = g_alvo;
	Quadro(3.0F); // deixa o aviso "alvo travado" expirar
	for (int g = 0; g < 360; g += 5) {
		const float r = static_cast<float>(g) * 0.0174533F;
		g_alvo.mundo = J.jogador + Vec { std::cos(r), std::sin(r) } * 120.0F;
		Quadro();
		const Vec e = Iso(g_alvo.mundo - J.jogador, 1), o = J.ultimaPonta - eu;
		for (Vec p : J.pontosDaSeta) semSobrepor = semSobrepor && !J.caixaDoTexto.Contem(p);
		naJanela = naJanela && J.caixaDoTexto.esquerda >= 0 && J.caixaDoTexto.topo >= 0 && J.caixaDoTexto.direita <= L && J.caixaDoTexto.base <= A;
		todas = todas && J.triangulos == 4 && naBorda(J.ultimaPonta) && (e.x * o.x + e.y * o.y) / (alvo::Tamanho(e) * alvo::Tamanho(o)) > 0.999F;
	}
	g_alvo = guardado;
	Conferir(semSobrepor && naJanela, "o texto não cobre a seta nem sai da janela nas 72 direções");
	Conferir(todas, "seta certa e na borda nas 72 direções ao redor do jogador");
	Gravar("build/cena_ponto.txt");

	Apertar(MapaDe(J.unidades[0].mundo) + Vec { 9, -5 });
	Conferir(g_alvo.tipo == Tipo::Waypoint && Perto(g_alvo.mundo, J.unidades[0].mundo, 0.01F), "encaixa no waypoint perto do cursor");
	Gravar("build/cena_waypoint.txt");
	Apertar(MapaDe(J.unidades[2].mundo) + Vec { -4, 6 });
	Conferir(g_alvo.tipo == Tipo::Saida, "encaixa na saída perto do cursor");
	Gravar("build/cena_saida.txt");
	Apertar(MapaDe(J.unidades[1].mundo));
	Conferir(g_alvo.tipo == Tipo::Ponto, "não confunde baú com waypoint");
	Conferir(Apertar(MapaDe(J.unidades[1].mundo) + Vec { 3, 3 }) == Input::ActionResult::Handled && !g_alvo.ativo, "apontar de novo para o alvo solta");

	// alvo longe demais para a projeção da tela
	Apertar(MapaDe({ 4760, 5010 })); Quadro();
	Conferir(g_alvo.ativo && J.triangulos == 4 && J.ultimaPonta.x < L * 0.1F, "muito longe: a seta funciona mesmo sem projeção");

	// anda a pé até a área vizinha, entra numa caverna e volta
	Apertar(MapaDe(livre));
	J.jogador = { 5040, 5010 }; Quadro(); J.area = 3; J.jogador = { 5042, 5010 }; Quadro();
	Conferir(J.triangulos > 0, "passar a pé para a área vizinha mantém o indicador");
	J.area = 9; J.jogador = { 12000, 900 }; Quadro(3.0F); Quadro();
	Conferir(g_alvo.ativo && J.triangulos == 0 && J.aneis == 0, "entrar numa caverna esconde o indicador");
	J.area = 3; J.jogador = { 5042, 5010 }; Quadro();
	Conferir(J.triangulos > 0, "voltar da caverna mostra o indicador de novo");

	J.jogador = { 5092, 5018 }; Quadro();
	Conferir(J.triangulos == 4 && Perto(J.ultimoAnel, TelaDe(g_alvo.mundo), 1.0F), "alvo visível: o anel fica em cima dele");
	J.mapaAberto = false; Gravar("build/cena_visivel.txt"); J.mapaAberto = true;
	J.jogador = { 5098, 5023 }; Quadro();
	Conferir(!g_alvo.ativo && !J.textos.empty() && J.textos.back().find("chegou") != std::string::npos, "chegar perto encerra o alvo e avisa");

	Apertar(MapaDe({ 5150, 5023 }));
	J.mapaAberto = false;
	Conferir(Apertar({ 100, 100 }) == Input::ActionResult::Handled && !g_alvo.ativo, "com o mapa fechado, a tecla solta o alvo");
	J.mapaAberto = true; Apertar(MapaDe({ 5150, 5023 })); J.partida = 2; Quadro();
	Conferir(!g_alvo.ativo, "partida nova apaga o alvo antigo");
	J.partida = 0;
	Conferir(Quadro() == Overlay::FrameResult::Nothing && Apertar({ 5, 5 }) == Input::ActionResult::Ignored, "fora de partida: não faz nada");
	Conferir(J.invalidos == 0, "nenhum desenho com valor inválido");
	D2RLoaderUnloadPlugin();
	std::cout << (falhas ? "\nHouve falhas.\n" : "\nTudo certo.\n");
	return falhas != 0;
}
