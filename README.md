# Reaper OBS Audio Bridge

Projeto de uma ponte própria de áudio leve para Windows: um VST3 no master do Reaper envia áudio ao OBS no mesmo computador, com a menor latência estável que a máquina permitir.

**Estado: especificação e scaffold de transporte. Ainda não existe plugin, receptor WASAPI ou driver funcional. Não há medição de latência nem teste de áudio realizado.**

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

## Scaffold disponível

`include/bridge/spsc_ring.hpp` contém uma fila SPSC estéreo float32 de capacidade fixa, limitada e sem alocações no push/pop. É somente um núcleo **dentro de um processo**: não deve ser mapeado entre processos como se fosse um protocolo pronto. O protocolo Windows, lifecycle, VST3 e WASAPI ainda serão implementados.

Com CMake 3.20+ e compilador C++20:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Os testes verificam ordem, wrap, limites, silêncio e concorrência do núcleo. Não validam transporte entre processos, compatibilidade com OBS nem latência. O workflow CI executa esse conjunto no Windows. Ainda não há SDK VST3 incluído ou downloads automáticos.

Para acessar em outro computador, entre na mesma conta GitHub autorizada e clone este repositório privado. Depois instale as ferramentas de desenvolvimento; não há binário utilizável neste estágio.
