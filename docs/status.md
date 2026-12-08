# Estado do protótipo 0.2.0

Implementados: IPC Windows limitado com ACL e layout fixo; exclusividade e recuperação de lease de processo morto; VST3 transparente 32/64 bits com transporte float32 estéreo 48 kHz; receptor WASAPI event-driven com MMCSS, diagnóstico separado, CSV e servo experimental de clock. Build com SDK MIT fixado, validator VST3, testes sintéticos e pacote CI.

Ainda precisam de validação nesta máquina: áudio Reaper→cabo→OBS→fones, latência total, CPU/RAM, estabilidade prolongada de clock, sleep/resume/desconexão e versões diferentes do OBS. Testes aprovados no CI não comprovam esses pontos.

Futuros incrementos: reconexão automática do endpoint, fade de saída/crossfade em perdas, percentis e tempo de callback, resampler de maior qualidade caso medições justifiquem. Rede fica para depois. Driver próprio só será considerado se o cabo existente se mostrar insuficiente por medição.

Os documentos architecture.md e plan.md preservam o desenho inicial; este arquivo e README descrevem o estágio implementado. Detalhes ainda planejados no desenho inicial (handshake dinâmico, múltiplos formatos e métricas completas) não devem ser lidos como funcionalidades já entregues.
