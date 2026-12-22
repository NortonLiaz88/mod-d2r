// Alvo: trava um lugar do mapa e mostra um indicador por cima do jogo.
// Usa só serviços públicos do D2RLoader Plugin SDK 0.6.0. Não altera a memória do jogo.
#include "geometria.h"

#include <D2RLPlugin/context.h>
#include <D2RLPlugin/input.h>
#include <D2RLPlugin/overlay.h>
#include <D2RLPlugin/units.h>
#include <D2RLPlugin/version.h>
#include <D2RLPlugin/world.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

namespace Input   = D2RL::Input;
namespace Overlay = D2RL::Overlay;
namespace Units   = D2RL::Units;
namespace World   = D2RL::World;
using alvo::Area;
using alvo::Vec;

// ---------- ajustes ----------
constexpr float RaioDeEncaixe   = 16.0F; // px no mapa: gruda em waypoint ou saída perto do cursor
constexpr float RaioDeChegada   = 6.0F;  // subtiles: distância em que o alvo conta como alcançado
constexpr float SaltoDeArea     = 60.0F; // subtiles: acima disso, trocar de área foi teleporte ou escada
constexpr float SegundosDeAviso = 2.5F;
constexpr float TamanhoDaSeta   = 60.0F; // px em 1080p; tudo escala com a altura da janela
constexpr float TamanhoDoTexto  = 28.0F;
constexpr uint32_t OperarWaypoint = 23; // Objects.txt, OperateFn "Waypoint Operate"

constexpr Overlay::Color Dourado { 1.00F, 0.83F, 0.24F, 1.00F };
constexpr Overlay::Color Azul { 0.30F, 0.65F, 1.00F, 1.00F };
constexpr Overlay::Color Verde { 0.29F, 0.87F, 0.50F, 1.00F };
constexpr Overlay::Color Branco { 1.00F, 1.00F, 1.00F, 1.00F };
constexpr Overlay::Color Preto { 0.00F, 0.00F, 0.00F, 0.85F };

enum class Tipo { Ponto, Waypoint, Saida };

struct Alvo {
	bool     ativo = false;
	Tipo     tipo  = Tipo::Ponto;
	Vec      mundo;
	uint64_t partida = 0;
	// Áreas ligadas a pé à área do alvo. Fora delas as coordenadas não se comparam.
	uint32_t areas[32] {};
	uint32_t quantasAreas = 0;

	[[nodiscard]] auto Alcanca(uint32_t area) const -> bool { return std::find(areas, areas + quantasAreas, area) != areas + quantasAreas; }
	void Ligar(uint32_t area) {
		if (!Alcanca(area) && quantasAreas < std::size(areas)) areas[quantasAreas++] = area;
	}
};

const D2RL::OverlayService* g_overlay  = nullptr;
const D2RL::UnitService*    g_unidades = nullptr;
const D2RL::WorldService*   g_mundo    = nullptr;
const D2RL::InputService*   g_entrada  = nullptr;

// O SDK chama a ação e o desenho na mesma thread (UI), então não há disputa.
Alvo     g_alvo;
uint32_t g_ultimaArea = 0;
Vec      g_ultimaPosicao;
char     g_aviso[96] {};
float    g_avisoRestante = 0;
float    g_relogio       = 0;

void Avisar(const char* texto) {
	std::snprintf(g_aviso, sizeof(g_aviso), "%s", texto);
	g_avisoRestante = SegundosDeAviso;
}

auto NomeDoTipo(Tipo tipo) -> const char* {
	switch (tipo) {
		case Tipo::Waypoint: return "Waypoint";
		case Tipo::Saida:    return "Saída";
		case Tipo::Ponto:    break;
	}
	return "Alvo";
}

auto CorDoTipo(Tipo tipo) -> Overlay::Color {
	switch (tipo) {
		case Tipo::Waypoint: return Azul;
		case Tipo::Saida:    return Verde;
		case Tipo::Ponto:    break;
	}
	return Dourado;
}

// ---------- leitura do jogo ----------
struct Jogador {
	Vec      mundo;
	uint32_t area    = 0;
	uint64_t partida = 0;
};

auto LerJogador(const D2RL::PluginContext* ctx, Jogador& jogador) -> bool {
	Units::SessionInfo sessao { .structSize = Units::SessionInfoSize };
	if (g_unidades->getSessionInfo(ctx, &sessao) != Units::Result::Success) return false;
	D2RL::UnitHandle unidade = D2RL::InvalidUnitHandle;
	if (g_unidades->getLocalPlayer(ctx, &unidade) != Units::Result::Success || unidade == D2RL::InvalidUnitHandle) return false;
	Units::UnitInfo info { .structSize = Units::UnitInfoSize };
	if (g_unidades->getUnitInfo(ctx, unidade, &info) != Units::Result::Success || info.levelId == 0) return false;
	jogador.mundo   = { static_cast<float>(info.preciseX) / 65536.0F, static_cast<float>(info.preciseY) / 65536.0F };
	jogador.area    = info.levelId;
	jogador.partida = sessao.generation;
	return true;
}

auto NoMapa(const D2RL::PluginContext* ctx, Vec mundo, Vec& ponto, bool* visivel = nullptr) -> bool {
	const Overlay::WorldPosition posicao { mundo.x, mundo.y };
	Overlay::Point               saida {};
	bool                         dentro = false;
	if (g_overlay->worldToAutomap(ctx, &posicao, &saida, &dentro) != Overlay::Result::Success) return false;
	ponto = { saida.x, saida.y };
	if (visivel != nullptr) *visivel = dentro;
	return true;
}

auto NaTela(const D2RL::PluginContext* ctx, Vec mundo, Vec& ponto, bool& visivel) -> bool {
	const Overlay::WorldPosition posicao { mundo.x, mundo.y };
	Overlay::Point               saida {};
	if (g_overlay->worldToScreen(ctx, &posicao, &saida, &visivel) != Overlay::Result::Success) return false;
	ponto = { saida.x, saida.y };
	return true;
}

// Mantém a lista de áreas em que o alvo ainda faz sentido.
void AcompanharAreas(const Jogador& jogador) {
	if (g_alvo.ativo && g_alvo.partida != jogador.partida) g_alvo = {};
	if (g_alvo.ativo && g_ultimaArea != 0 && g_ultimaArea != jogador.area) {
		const bool aPe = alvo::Tamanho(jogador.mundo - g_ultimaPosicao) < SaltoDeArea;
		if (aPe && g_alvo.Alcanca(g_ultimaArea)) g_alvo.Ligar(jogador.area);
	}
	g_ultimaArea    = jogador.area;
	g_ultimaPosicao = jogador.mundo;
}

// ---------- travar ----------
struct Encaixe {
	Vec   cursor;
	float melhor = RaioDeEncaixe;
	bool  achou  = false;
	Tipo  tipo   = Tipo::Ponto;
	Vec   mundo;
};

auto __cdecl ProcurarEncaixe(const D2RL::PluginContext* ctx, const Units::UnitInfo* unidade, void* dados) noexcept -> Units::Visit {
	auto& encaixe = *static_cast<Encaixe*>(dados);
	Tipo  tipo    = Tipo::Saida;
	if (unidade->identity.type == D2RL::Lifecycle::UnitType::Object) {
		if (g_mundo == nullptr) return Units::Visit::Continue;
		D2RL::UnitHandle  objeto = D2RL::InvalidUnitHandle;
		World::ObjectInfo info { .structSize = World::ObjectInfoSize };
		if (g_unidades->handleFromIdentity(ctx, &unidade->identity, &objeto) != Units::Result::Success) return Units::Visit::Continue;
		if (g_mundo->getObjectInfo(ctx, objeto, &info) != World::Result::Success || info.operateFunction != OperarWaypoint) return Units::Visit::Continue;
		tipo = Tipo::Waypoint;
	}
	const Vec mundo { static_cast<float>(unidade->x), static_cast<float>(unidade->y) };
	Vec       ponto;
	if (!NoMapa(ctx, mundo, ponto)) return Units::Visit::Continue;
	const float distancia = alvo::Tamanho(ponto - encaixe.cursor);
	if (distancia < encaixe.melhor) {
		encaixe.melhor = distancia;
		encaixe.achou  = true;
		encaixe.tipo   = tipo;
		encaixe.mundo  = mundo;
	}
	return Units::Visit::Continue;
}

auto __cdecl AoTravar(const D2RL::PluginContext* ctx, const Input::ActionEvent* evento, void*) noexcept -> Input::ActionResult {
	if (!Input::HasActionEventField(evento, Input::ActionEventRequiredSize) || evento->kind != Input::ActionEventKind::Pressed) return Input::ActionResult::Ignored;
	Jogador jogador;
	if (!LerJogador(ctx, jogador)) return Input::ActionResult::Ignored;
	AcompanharAreas(jogador);

	Overlay::AutomapInfo mapa { .structSize = Overlay::AutomapInfoSize };
	const bool           mapaAberto = g_overlay->getAutomapInfo(ctx, &mapa) == Overlay::Result::Success && mapa.shown != 0;
	Input::InputState    entrada { .structSize = Input::InputStateSize };
	if (g_entrada->getInputState(ctx, &entrada) != Input::Result::Success) return Input::ActionResult::Ignored;
	const Vec  cursor { static_cast<float>(entrada.pointerX), static_cast<float>(entrada.pointerY) };
	const Area area { mapa.rectangle.left, mapa.rectangle.top, mapa.rectangle.right, mapa.rectangle.bottom };

	// Fora do mapa, a tecla solta o alvo.
	if (!mapaAberto || !area.Contem(cursor)) {
		if (!g_alvo.ativo) {
			Avisar("Abra o mapa, aponte para um lugar e aperte a tecla");
			return Input::ActionResult::Ignored;
		}
		g_alvo = {};
		Avisar("Alvo solto");
		return Input::ActionResult::Handled;
	}

	// Apontar de novo para o alvo atual também solta.
	Vec atual;
	if (g_alvo.ativo && g_alvo.Alcanca(jogador.area) && NoMapa(ctx, g_alvo.mundo, atual) && alvo::Tamanho(atual - cursor) < RaioDeEncaixe) {
		g_alvo = {};
		Avisar("Alvo solto");
		return Input::ActionResult::Handled;
	}

	constexpr float Passo = 20.0F;
	Vec             origem, passoX, passoY, mundo;
	if (!NoMapa(ctx, jogador.mundo, origem) || !NoMapa(ctx, jogador.mundo + Vec { Passo, 0 }, passoX) || !NoMapa(ctx, jogador.mundo + Vec { 0, Passo }, passoY)
	    || !alvo::MapaParaMundo(jogador.mundo, Passo, origem, passoX, passoY, cursor, mundo)) {
		Avisar("Não consegui ler o mapa aqui");
		return Input::ActionResult::Handled;
	}

	Encaixe                encaixe { .cursor = cursor };
	const Units::UnitQuery busca {
		.structSize = Units::UnitQuerySize,
		.kindMask   = Units::KindObject | Units::KindTile,
		.classId    = D2RL::Lifecycle::InvalidUnitId,
		.owner      = D2RL::InvalidUnitHandle,
		.center     = D2RL::InvalidUnitHandle,
	};
	g_unidades->forEachUnit(ctx, &busca, ProcurarEncaixe, &encaixe, nullptr);

	g_alvo         = {};
	g_alvo.ativo   = true;
	g_alvo.tipo    = encaixe.achou ? encaixe.tipo : Tipo::Ponto;
	g_alvo.mundo   = encaixe.achou ? encaixe.mundo : mundo;
	g_alvo.partida = jogador.partida;
	g_alvo.Ligar(jogador.area);
	char texto[96];
	std::snprintf(texto, sizeof(texto), "%s: alvo travado", NomeDoTipo(g_alvo.tipo));
	Avisar(texto);
	return Input::ActionResult::Handled;
}

// ---------- desenho ----------
struct Pincel {
	const D2RL::PluginContext* ctx;
	const Overlay::Frame*      quadro;

	void Triangulo(Vec a, Vec b, Vec c, Overlay::Color cor) const {
		const Overlay::Vertex v[3] { { { a.x, a.y }, {}, cor }, { { b.x, b.y }, {}, cor }, { { c.x, c.y }, {}, cor } };
		constexpr uint16_t    i[3] { 0, 1, 2 };
		g_overlay->drawTriangles(ctx, quadro->canvas, Overlay::InvalidImageHandle, v, 3, i, 3);
	}
	// Seta apontando para `dir`, com contorno escuro para aparecer em qualquer fundo.
	void Seta(Vec ponta, Vec dir, float tamanho, Overlay::Color cor) const {
		const float n = alvo::Tamanho(dir);
		if (n < 1e-4F) return;
		const Vec  d = dir * (1.0F / n), lado { -d.y, d.x };
		const auto forma = [&](float folga, Overlay::Color c) {
			const Vec p = ponta + d * (folga * 1.6F), fundo = ponta - d * (tamanho + folga), dobra = ponta - d * (tamanho * 0.68F + folga);
			const Vec a = fundo + lado * (tamanho * 0.62F + folga), b = fundo - lado * (tamanho * 0.62F + folga);
			Triangulo(p, a, dobra, c);
			Triangulo(p, dobra, b, c);
		};
		forma(tamanho * 0.12F, Preto);
		forma(0, cor);
	}
	void Anel(Vec centro, float raio, float espessura, Overlay::Color cor) const {
		const Overlay::Point c { centro.x, centro.y };
		g_overlay->drawCircle(ctx, quadro->canvas, &c, raio, &Preto, espessura + 2.5F);
		g_overlay->drawCircle(ctx, quadro->canvas, &c, raio, &cor, espessura);
	}
	[[nodiscard]] auto Medir(const char* texto, float tamanho) const -> Vec {
		const Overlay::MeasureTextRequest medir {
			.structSize = Overlay::MeasureTextRequestSize, .canvas = quadro->canvas, .textSize = tamanho, .text = texto, .textLength = static_cast<uint32_t>(std::strlen(texto))
		};
		Overlay::TextMetrics medida { .structSize = Overlay::TextMetricsSize };
		if (g_overlay->measureText(ctx, &medir, &medida) != Overlay::Result::Success) return {};
		return { medida.width, medida.height };
	}
	void Texto(Vec centro, const char* texto, Overlay::Color cor, float tamanho, const Area& limite) const {
		const auto  bytes  = static_cast<uint32_t>(std::strlen(texto));
		const Vec   medida = Medir(texto, tamanho);
		const float x      = std::clamp(centro.x - medida.x * 0.5F, limite.esquerda, std::max(limite.esquerda, limite.direita - medida.x));
		const float y      = std::clamp(centro.y - medida.y * 0.5F, limite.topo, std::max(limite.topo, limite.base - medida.y));
		const auto  escrever = [&](float dx, float dy, Overlay::Color c) {
            const Overlay::TextRequest pedido { .structSize = Overlay::TextRequestSize, .canvas = quadro->canvas, .position = { x + dx, y + dy }, .color = c, .textSize = tamanho, .text = texto, .textLength = bytes };
            g_overlay->drawText(ctx, &pedido);
		};
		escrever(1.5F, 1.5F, Preto);
		escrever(0, 0, cor);
	}
};

auto __cdecl AoDesenhar(const D2RL::PluginContext* ctx, const Overlay::Frame* quadro, void*) noexcept -> Overlay::FrameResult {
	g_relogio        = std::fmod(g_relogio + quadro->deltaTimeSeconds, 1000.0F);
	g_avisoRestante -= quadro->deltaTimeSeconds;

	Jogador jogador;
	if (!LerJogador(ctx, jogador)) return Overlay::FrameResult::Nothing;
	AcompanharAreas(jogador);

	const Pincel pincel { ctx, quadro };
	const float  L = quadro->screenWidth, A = quadro->screenHeight, u = A / 1080.0F;
	const Area   tela { 8 * u, 8 * u, L - 8 * u, A - 8 * u };
	bool         desenhou = false;

	if (g_alvo.ativo && g_alvo.Alcanca(jogador.area)) {
		const Vec   caminho   = g_alvo.mundo - jogador.mundo;
		const float distancia = alvo::Tamanho(caminho);
		if (distancia <= RaioDeChegada) {
			char texto[96];
			std::snprintf(texto, sizeof(texto), "%s: você chegou", NomeDoTipo(g_alvo.tipo));
			g_alvo = {};
			Avisar(texto);
		} else {
			const auto  cor   = CorDoTipo(g_alvo.tipo);
			const float pulso = 0.5F + 0.5F * std::sin(g_relogio * 4.0F);
			char        texto[64];
			std::snprintf(texto, sizeof(texto), "%s  %d m", NomeDoTipo(g_alvo.tipo), alvo::SubtilesParaMetros(distancia));

			// A barra de vida e skills ocupa a parte de baixo, por isso a margem maior ali.
			const Area livre { L * 0.05F, A * 0.08F, L * 0.95F, A * 0.80F };
			Vec        eu, ponto, frente;
			bool       euVisivel = false, visivel = false, ignorar = false;
			const bool temAlvo = NaTela(ctx, g_alvo.mundo, ponto, visivel);
			if (temAlvo && visivel && livre.Contem(ponto)) {
				pincel.Anel(ponto, (26 + 6 * pulso) * u, 3.5F * u, cor);
				const Vec ponta = ponto - Vec { 0, (42 + 10 * pulso) * u };
				pincel.Seta(ponta, { 0, 1 }, 44 * u, cor);
				pincel.Texto(ponta - Vec { 0, 70 * u }, texto, Branco, TamanhoDoTexto * u, tela);
				desenhou = true;
			} else if (NaTela(ctx, jogador.mundo, eu, euVisivel) && NaTela(ctx, jogador.mundo + caminho * (std::min(distancia, 8.0F) / distancia), frente, ignorar)) {
				// Longe da câmera a projeção pode falhar, então a direção vem de um ponto perto do jogador.
				Vec borda;
				if (alvo::PontoNaBorda(livre, eu, frente - eu, borda)) {
					const Vec dir = (frente - eu) * (1.0F / std::max(alvo::Tamanho(frente - eu), 1e-4F));
					pincel.Seta(borda + dir * (6 * pulso * u), dir, TamanhoDaSeta * u, cor);
					// O recuo depende da largura do texto, para ele nunca cobrir a seta.
					const Vec   medida = pincel.Medir(texto, TamanhoDoTexto * u);
					const float meia   = (std::fabs(dir.x) * medida.x + std::fabs(dir.y) * medida.y) * 0.5F;
					const float recuo  = TamanhoDaSeta * 1.3F * u + meia;
					pincel.Texto(borda - dir * recuo, texto, Branco, TamanhoDoTexto * u, tela);
					desenhou = true;
				}
			}

			Vec  noMapa;
			bool dentro = false;
			if (NoMapa(ctx, g_alvo.mundo, noMapa, &dentro) && dentro) {
				pincel.Anel(noMapa, (9 + 3 * pulso) * u, 2.5F * u, cor);
				desenhou = true;
			}
		}
	}

	if (g_avisoRestante > 0) {
		pincel.Texto({ L * 0.5F, A * 0.16F }, g_aviso, Branco, 28 * u, tela);
		desenhou = true;
	}
	return desenhou ? Overlay::FrameResult::Drawn : Overlay::FrameResult::Nothing;
}

constexpr D2RL::PluginInfo Informacoes {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = "alvo-do-mapa",
	.name        = "Alvo do Mapa",
	.version     = "0.1.0",
	.author      = "mod-d2r",
	.description = "Trava um lugar do mapa e mostra um indicador por cima do jogo.",
	.flags       = D2RL::PluginFlags::Client,
};

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* { return &Informacoes; }

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* ctx) noexcept -> bool {
	if (!D2RL::HasContext(ctx)) return false;
	const bool servicos = ctx->QueryService(&g_overlay) == D2RL::ServiceQueryResult::Success && ctx->QueryService(&g_unidades) == D2RL::ServiceQueryResult::Success
	                      && ctx->QueryService(&g_entrada) == D2RL::ServiceQueryResult::Success;
	// worldToAutomap e getInputState chegaram no SDK 0.6.0, com o D2RLoader 1.4.2.
	if (!servicos || !D2RL::HasOverlayServiceField(g_overlay, D2RL::OverlayServiceWorldToAutomapFieldEnd) || g_overlay->worldToAutomap == nullptr
	    || !D2RL::HasInputServiceField(g_entrada, offsetof(D2RL::InputService, getInputState) + sizeof(void*)) || g_entrada->getInputState == nullptr
	    || !D2RL::HasUnitServiceField(g_unidades, D2RL::UnitServiceRequiredSize)) {
		ctx->LogError("Alvo do Mapa precisa do D2RLoader 1.4.2 ou mais recente.");
		return false;
	}
	// Sem o serviço de mundo o plugin funciona, só não reconhece waypoints.
	if (ctx->QueryService(&g_mundo) != D2RL::ServiceQueryResult::Success || !D2RL::HasWorldServiceField(g_mundo, offsetof(D2RL::WorldService, getObjectInfo) + sizeof(void*))) g_mundo = nullptr;

	const Input::ActionRegistration acao {
		.structSize       = Input::ActionRegistrationSize,
		.logicalId        = "travar-alvo",
		.displayName      = "Travar alvo no mapa",
		.category         = "Alvo do Mapa",
		.defaultPrimary   = { .key = Input::Key::MiddleMouse },
		.defaultSecondary = { .key = Input::Key::F9 },
		.callback         = AoTravar,
	};
	Input::ActionHandle tecla = Input::InvalidHandle;
	if (g_entrada->registerAction(ctx, &acao, &tecla) != Input::Result::Success) return false;

	const Overlay::FrameListenerRegistration desenho {
		.structSize = Overlay::FrameListenerRegistrationSize,
		.phase      = Overlay::Phase::AfterGameUi,
		.callback   = AoDesenhar,
	};
	Overlay::ListenerHandle ouvinte = Overlay::InvalidListenerHandle;
	if (g_overlay->registerFrameListener(ctx, &desenho, &ouvinte) != Overlay::Result::Success) return false;
	ctx->LogInfo("Alvo do Mapa carregado.");
	return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { g_alvo = {}; }
