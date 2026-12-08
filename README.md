# Reaper OBS Audio Bridge

Projeto de uma ponte própria de áudio leve para Windows: um VST3 no master do Reaper envia áudio ao OBS no mesmo computador, com a menor latência estável que a máquina permitir.

**Estado: protótipo 0.2.0 com VST3, IPC Windows e receptor WASAPI implementados. A validação de áudio real Reaper/cabo/OBS e a latência até os fones ainda precisam ser realizadas. Não existe driver próprio.** Veja cada execução em [Actions](https://github.com/LuksMoreira/reaper-obs-audio-bridge/actions).

## Prioridades

- Pouca RAM e CPU; um único receptor nativo, sem navegador, servidor ou serviços auxiliares.
- Retorno ouvido exclusivamente pelo OBS. A latência relevante inclui esse retorno completo; buffer de 100–300 ms não é um requisito aceitável presumido.
- Continuar operando após atualizações do OBS, reduzindo dependência de sua ABI. Compatibilidade futura universal e áudio sem cortes sob sobrecarga não podem ser garantidos.
- ReaStream, NDI, plugin ASIO e ReaRoute já foram tentados com problemas. Este projeto desenvolve uma solução própria.
- Rede é possibilidade posterior, fora do primeiro transporte local.

## Caminho proposto

```text
Reaper → VST3 no master → memória compartilhada → receptor nativo WASAPI
       → endpoint de reprodução de cabo virtual → endpoint de captura
       → fonte Captura de entrada de áudio do OBS → monitoramento → fones
```

O receptor em espaço de usuário **não cria sozinho um dispositivo de captura**. A primeira integração pode usar um cabo virtual já instalado, explicitamente como dependência provisória. Para independência desse cabo, será necessário desenvolver, instalar e assinar um driver virtual próprio. Isso exige trabalho de kernel, ferramentas WDK, distribuição e manutenção; não é um simples executável. Nenhum driver foi instalado e nenhuma configuração de áudio foi alterada por este projeto.

O OBS vê uma entrada padrão do Windows em vez de carregar código deste projeto. Isso reduz acoplamento às versões do OBS, mas preserva dependências do Windows, do dispositivo virtual e do comportamento de captura/monitoramento do OBS. Veja [arquitetura](docs/architecture.md), [plano](docs/plan.md) e [fontes oficiais](docs/sources.md).

## Componentes disponíveis

`src/plugin.cpp` implementa o VST3 transparente no master. `include/bridge/ipc.hpp` implementa o mapping Windows por usuário/sessão, com ACL e índices Interlocked. `src/receiver.cpp` implementa saída WASAPI event-driven com seleção explícita do endpoint e diagnóstico separado do loop de áudio. `include/bridge/playout.hpp` contém recuperação de fila e correção experimental de clock por interpolação linear limitada a ±1000 ppm. A fila antiga `spsc_ring.hpp` permanece como núcleo de referência intraprocesso.

Com Windows x64, Git, CMake 3.25+ e Visual Studio 2022 Build Tools com C++ e Windows SDK:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --target ReaperObsBridge bridge-receiver ipc_test ring_test plugin_test
ctest --test-dir build -C Release --output-on-failure
```

O build baixa o SDK VST3 oficial MIT no commit fixado `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`, com submódulos fixados. Usa runtime MSVC estático. Não instala nem cria links de plugins. Para IPC/receptor sem SDK: `-DBRIDGE_BUILD_VST3=OFF`. O runner/compilador pode evoluir: não se promete identidade binária bit a bit.

Os testes cobrem fila, IPC entre processos, crash/reanexação e chamadas VST3→IPC sintéticas, com transparência, silêncio, offline e consumidor ausente. O build executa o validator oficial VST3. Não validam cabo, Reaper/OBS reais ou latência. `plugin_test` usa stream `main`: rode sem outra instância desta ponte ativa. O CI empacota executável, VST3, documentação e licenças como artefato ZIP.

## Instalação e uso inicial

Baixe o ZIP de um workflow concluído em Actions ou compile. Preserve a pasta inteira `ReaperObsBridge.vst3` ao extrair. Copie-a para um diretório VST3 reconhecido pelo Reaper (ou adicione uma pasta própria nas preferências e faça rescan). Saídas do build: `build/VST3/Release/ReaperObsBridge.vst3` e `build/Release/bridge-receiver.exe`.

No Reaper, use 48 kHz e uma única instância **Reaper OBS Bridge** no master, após os efeitos que deseja enviar. O plugin preserva a saída original do host, incluindo float64; o transporte é float32 estéreo. Outras taxas ficam transparentes, mas não transmitem. Prefetch/offline não transmitem. Há bypass na interface genérica do host, sem GUI própria.

Liste os endpoints e escolha explicitamente o ID do lado de **reprodução** do cabo virtual já instalado:

```powershell
.\bridge-receiver.exe --list
.\bridge-receiver.exe --device '{ID completo do lado de reprodução do cabo}' --target 128 --csv '.\medicao.csv'
```

No OBS adicione **Captura de entrada de áudio**, escolhendo o lado de **captura/gravação** correspondente do cabo. Para ouvir pelo OBS, selecione o monitoramento dessa fonte e seus fones. Evite duplicar o cabo na captura global ou capturar o retorno dos fones novamente. Nenhuma dessas mudanças é aplicada automaticamente.

`--target` aceita 64–4096 frames, padrão 128 (2,67 ms só de fila alvo). O receptor tenta o menor período WASAPI válido informado pelo endpoint; `--period N` seleciona outro período permitido. Buffer efetivo é exibido. Não há fallback silencioso para buffers grandes nem mudança do dispositivo padrão. Falhas de endpoint encerram o receptor com mensagem; reabra-o após verificar o cabo. Use `--help` para opções.

## Limites desta versão

- Estéreo a 48 kHz, uma instância emissora/receptora por usuário/sessão. Cabo existente não incluído nem instalado. Driver próprio só será considerado após medições.
- Sem reconexão automática de endpoint ou rede; recuperação do emissor usa descarte de dados antigos e fade de entrada. Fade de saída/crossfade em perdas ainda não implementado.
- Compensação de clock experimental por interpolação linear, não um SRC de masterização. Requer teste prolongado de qualidade e estabilidade em dispositivos reais.
- Diagnóstico de fila, perdas, silêncio, skips, relógio e correção em ppm. Percentis, tempo de callback e CPU/RAM ainda não medidos. Contadores incluem espera inicial.
- Callback do emissor não aloca nem espera. Receptor usa uma thread de render e uma de diagnóstico. Sob sobrecarga ainda podem ocorrer cortes; não há garantia de latência total.

Veja [uso, diagnóstico e medição](docs/usage.md), [validação realizada](docs/validation.md), [estado da implementação](docs/status.md) e [licenças](THIRD_PARTY_NOTICES.md). O repositório é público e pode ser clonado em outro computador sem autenticação.
