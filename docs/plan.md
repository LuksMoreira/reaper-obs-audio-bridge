# Plano de implementação

**Atualização 0.2.0:** itens de software 1–4 e servo experimental do item 5 implementados. Consulte [estado atual](status.md). Os gates de áudio real, desempenho e compatibilidade não estão comprovados por implementação ou CI sintético.

1. **Núcleo (scaffold atual):** SPSC limitada intraprocesso e testes. Obter execução CI verde e medir concorrência, sem alegar áudio funcionando.
2. **IPC Windows:** mapping, ACL, layout versionado, Interlocked, handshake e executáveis sintéticos produtor/consumidor. Testar wrap, formatos inválidos, consumidor morto, reinícios e isolamento entre sessões. Gate: memória limitada e nenhum bloqueio no produtor.
3. **VST3:** fixar commit do SDK oficial e revisar licença/avisos dessa revisão; implementar efeito transparente no master, parâmetros mínimos, estado e lifecycle. Validar com validator do SDK e Reaper, incluindo render offline, bypass, silêncio, blocos variáveis e duas instâncias. Gate: áudio do host preservado mesmo sem receptor.
4. **Receptor WASAPI:** seleção explícita de endpoint, eventos, períodos consultados, silêncio em underrun, descarte de backlog, diagnóstico e recuperação. Integração inicial depende de cabo virtual existente escolhido conscientemente; não instalar automaticamente. Gate: tom/impulso chega ao OBS como fonte padrão e reconecta sem travar Reaper.
5. **Latência e drift:** medir o caminho completo, resampling adaptativo, carga real e orçamento de CPU/RAM; registrar hardware, Windows, Reaper, OBS, driver, formato e períodos. Gate: relatório reproduzível; não considerar buffer configurado evidência de latência final.
6. **Compatibilidade:** repetir captura e monitoramento em versões estável anterior/atual do OBS, mantendo integração por endpoint e sem SDK OBS. Empacotar binários e instruções somente após validação. Não declarar execução dessas verificações antecipadamente.
7. **Driver próprio (decisão posterior):** prova de conceito separada baseada em estudos de SysVAD, revisar arquitetura/segurança, WDK, assinatura/distribuição e custos. Não inserir driver fictício no receptor nem instruir desativação de segurança para uso cotidiano.
8. **Rede (posterior):** medir necessidade real; protocolo, jitter buffer, perdas, clocks e segurança próprios. Não comprometer simplicidade do uso no mesmo PC.

## Fora do escopo inicial

Plugin nativo OBS, instalador de driver, rede, UI pesada e garantia de compatibilidade universal. O estado acima atualiza o plano inicial; medições e validações físicas continuam pendentes.
