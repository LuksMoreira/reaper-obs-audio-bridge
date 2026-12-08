# Uso, diagnóstico e medição

## Opções

```text
bridge-receiver --list
bridge-receiver --device ID [--target 128] [--period N] [--seconds N] [--csv PATH] [--stream main]
```

`--list` só enumera endpoints ativos de reprodução, sem abrir stream. `--device` é obrigatório para transmitir; use o lado de reprodução do cabo, não seus fones. O OBS captura o lado de gravação correspondente. Um dispositivo só de captura é rejeitado. Reaper e receptor devem usar a mesma conta e sessão Windows. O ID pode mudar se reinstalar o cabo.

O VST3 usa stream `main`; `--stream` serve aos testes IPC, não seleciona outra instância do VST3. Uma segunda instância fica transparente, sem transmissão. Após liberar a primeira, desative/reative a segunda para anexar novamente. Não há popup nem reconexão no callback.

`--target` é ocupação residual desejada, não tamanho do buffer do driver. O receptor imprime períodos mínimo/máximo/múltiplo, selecionado e buffer efetivo. Tenta o mínimo, sem mudar formato global nem usar exclusive mode. Uma falha ao abrir o período retorna HRESULT e encerra sem fallback oculto. É possível escolher outro período válido explicitamente com `--period`. Não presumir que o período do engine ou GetStreamLatency meça atraso até os fones.

## Diagnóstico

Uma thread separada imprime uma linha por segundo e grava CSV opcional. Contadores são cumulativos enquanto o mapping existir, incluindo sessões anteriores mantidas por algum processo e silêncio na espera inicial.

| Campo | Significado |
| --- | --- |
| queue / min / max | Frames da fila e extremos amostrados no render; sem buffers WASAPI/OBS |
| produced / consumed | Frames publicados/lidos antes da interpolação |
| drop | Frames novos rejeitados por fila cheia, bloco inteiro |
| missing | Frames preenchidos com silêncio, inclusive espera/rebuffer inicial |
| skip | Backlog descartado para recuperar atraso |
| correction_ppm | Correção do servo, não medição direta do drift de hardware |
| clock_position / frequency | Posição/unidade do relógio WASAPI; posição/frequência dá segundos |
| clock_qpc_100ns | Timestamp QPC de IAudioClock normalizado em 100 ns |
| padding | Frames no endpoint antes de refill |
| producer_pid / heartbeat | PID registrado e blocos publicados; PID pode ficar obsoleto após crash, heartbeat parado indica falta de progresso |

Console também mostra `host-rate` (precisa ser 48000), `mode` (0 = realtime VST3) e `bypass` (1 impede envio). Se o host parar callbacks, essas observações ficam antigas. Silêncio musical continua publicando blocos e avançando heartbeat.

Se producer=0, verifique plugin ativo no master, mesma conta/sessão e exclusividade. Se heartbeat avança e consumed avança, mas OBS não recebe, confira pareamento dos endpoints do cabo e fonte do OBS. `missing` crescente após início indica starvation; avalie CPU, bloco do Reaper e período/target, alterando uma coisa por vez. `drop` indica produtor mais rápido ou consumidor ausente/lento; `skip` recupera backlog. Endpoint removido ou sleep/resume pode exigir reabrir receptor; Reaper continua passando áudio.

## Medição necessária nesta máquina

Registre hardware/Windows, Reaper/OBS/cabo, sample rate, bloco Reaper, plugins/PDC, target, período e buffer real. Compare 64/128/256 frames por 30–60 min em carga usual. Meça perdas, atraso e CPU/RAM com Gerenciador de Tarefas/Performance Monitor para receptor, Reaper e OBS separadamente. Percentis de jitter, tempo de callback e uso de memória ainda não são exportados pelo programa.

Teste parada/retomada do host, encerramento/reabertura do receptor, OBS fechado/aberto e mudança de endpoint. Essas validações físicas ainda não foram executadas.

Latência ouvida inclui instrumento/entrada + bloco/plugins/PDC Reaper + fila IPC + WASAPI + cabo + captura/buffers OBS + monitoramento + saída Windows/driver/DAC. A fila alvo de 128 frames corresponde só a 2,67 ms e não limita a soma.

Sem escuta direta do Reaper: grave impulso de referência e áudio recebido pelo OBS para correlação (mede chegada ao OBS). Para incluir monitoramento, grave eletricamente a saída dos fones com referência simultânea e calibre a interface de medição. Loopback WASAPI só aproxima o ponto digital, não comprova DAC/fones. Sem acesso à saída para captura, registre latência final como não medida.

CI testa software sintético, sem cabo ou sessão Reaper/OBS do usuário. O passo manual mínimo é inserir o VST3 no master, abrir o receptor no ID correto do cabo e conferir medidor e retorno da fonte correspondente no OBS, começando com volume baixo.
