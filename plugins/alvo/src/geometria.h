#pragma once
// Matemática pura do plugin Alvo. Não depende do jogo nem do SDK.
#include <cmath>

namespace alvo {

struct Vec {
	float x = 0, y = 0;
};

inline auto operator+(Vec a, Vec b) -> Vec { return { a.x + b.x, a.y + b.y }; }
inline auto operator-(Vec a, Vec b) -> Vec { return { a.x - b.x, a.y - b.y }; }
inline auto operator*(Vec a, float k) -> Vec { return { a.x * k, a.y * k }; }
inline auto Tamanho(Vec v) -> float { return std::sqrt(v.x * v.x + v.y * v.y); }

struct Area {
	float esquerda = 0, topo = 0, direita = 0, base = 0;
	[[nodiscard]] auto Contem(Vec p) const -> bool { return p.x >= esquerda && p.x <= direita && p.y >= topo && p.y <= base; }
};

// O SDK converte mundo -> mapa, mas não o contrário. Como a projeção do mapa é
// linear, três pontos bastam para invertê-la: a origem e um passo em cada eixo.
inline auto MapaParaMundo(Vec origemMundo, float passo, Vec mapaOrigem, Vec mapaPassoX, Vec mapaPassoY, Vec ponto, Vec& mundo) -> bool {
	const Vec   ex  = mapaPassoX - mapaOrigem;
	const Vec   ey  = mapaPassoY - mapaOrigem;
	const float det = ex.x * ey.y - ex.y * ey.x;
	if (!std::isfinite(det) || std::fabs(det) < 1e-4F) return false;
	const Vec d = ponto - mapaOrigem;
	mundo       = origemMundo + Vec { (d.x * ey.y - d.y * ey.x) / det, (ex.x * d.y - ex.y * d.x) / det } * passo;
	return std::isfinite(mundo.x) && std::isfinite(mundo.y);
}

// Ponto onde a reta que sai de `centro` na direção `dir` encontra a borda da área.
inline auto PontoNaBorda(const Area& area, Vec centro, Vec dir, Vec& ponto) -> bool {
	const float n = Tamanho(dir);
	if (!std::isfinite(n) || n < 1e-4F) return false;
	const float meioX = (area.esquerda + area.direita) * 0.5F, meioY = (area.topo + area.base) * 0.5F;
	if (!area.Contem(centro)) centro = { meioX, meioY };
	dir     = dir * (1.0F / n);
	float t = 1e9F;
	if (dir.x > 1e-5F) t = std::fmin(t, (area.direita - centro.x) / dir.x);
	if (dir.x < -1e-5F) t = std::fmin(t, (area.esquerda - centro.x) / dir.x);
	if (dir.y > 1e-5F) t = std::fmin(t, (area.base - centro.y) / dir.y);
	if (dir.y < -1e-5F) t = std::fmin(t, (area.topo - centro.y) / dir.y);
	ponto = centro + dir * t;
	return true;
}

// Um subtile equivale a 2/3 de jarda, ou cerca de 0,61 m.
inline auto SubtilesParaMetros(float subtiles) -> int { return static_cast<int>(std::lround(subtiles * 0.61F)); }

}
