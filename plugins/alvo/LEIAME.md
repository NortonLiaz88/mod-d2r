# Alvo do Mapa

Plugin para o D2RLoader. Trava um lugar do mapa e mostra um indicador por cima do jogo.
**Estado:** passa nos testes do jogo simulado. Ainda não foi testado no D2R de verdade.

## Instalar
1. Faça uma cópia dos seus saves.
2. Instale o D2RLoader **1.4.2 ou mais recente** (https://d2rloader.net).
3. Copie `pronto/d2rl-alvo-do-mapa.dll` para `<pasta do D2R>/d2rloader/plugins/`.
4. Abra o jogo pelo D2RLoader, com um personagem offline.

## Usar
- **Travar:** abra o mapa, aponte o mouse para um lugar e clique com o **botão do meio** (ou aperte **F9**).
- **Soltar:** aponte de novo para o alvo, ou aperte a tecla com o mapa fechado.
- **Trocar a tecla:** Opções > Controles > Alvo do Mapa.

| Cor | Significa |
|---|---|
| Azul | Waypoint (encaixa sozinho se o cursor estiver perto) |
| Verde | Saída (idem) |
| Dourado | Um ponto qualquer |

## Limites
- A seta aponta em linha reta, sem desviar de paredes.
- O encaixe só acha waypoints e saídas que o jogo já carregou. Longe deles, trava o ponto exato do cursor.
- Ao entrar em outra área por escada ou portal, o indicador some. Ele volta quando você retorna.

## Compilar
`./compilar.sh` baixa o SDK, roda os testes e gera a DLL (Linux ou WSL).
Os tamanhos, cores e distâncias ficam no começo de `src/alvo.cpp`.
