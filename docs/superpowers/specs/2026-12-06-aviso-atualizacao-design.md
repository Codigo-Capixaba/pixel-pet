# Aviso de atualização no pet + item no menu

## Intenção
Hoje a atualização baixa e troca o exe sozinha, sem o usuário perceber. O pet deve avisar que chegou novidade (balão de pensamento) e deixar a atualização como um item do menu, para o usuário aplicar quando quiser.

## Objetivos
- Balão "Chegou novidade!" quando a atualização fica pronta.
- Item "Atualizar para vX.Y.Z" no menu de clique direito, só enquanto houver atualização pronta.
- Checagem a cada 2h.

## Não objetivos
- Não mexe no fluxo de download, SHA-256 nem na troca de exe (`atualizacao_trocar` / `atualizacao_desfazer`).
- Sem notas de versão, sem janela de confirmação.

## Anti-objetivo
Trocar o exe sem o usuário ter clicado.

## Abordagens consideradas
1. **Balão + item no menu, sem troca automática (escolhida).** Simples, o usuário decide quando.
2. Balão + item no menu + troca automática após ~24h se ignorar. Mais complexo (timer extra, persistência do "visto") e contraria o "fica no menu".
3. Diálogo (MessageBox) ao achar versão. Interrompe o usuário; não é o jeito do pet.

## Design
- `atualizar.c/h`: guardar a tag da versão baixada (`atualizacao_versao()` devolve a string, NULL se não há). `INTERVALO_MS` passa a 2h. A thread continua parando ao achar versão.
- `main.c`:
  - `desenhar_balao` recebe o texto por parâmetro; "Cerebrando…" segue no uso normal.
  - Ao detectar `atualizacao_pronta()` pela primeira vez, o pet entra em `E_PENSANDO` por ~7 s mostrando "Chegou novidade!" (flag de aviso já dado, uma vez por execução).
  - `tick_lento` deixa de chamar `aplicar_atualizacao()` sozinho.
  - `abrir_menu` adiciona "Atualizar para vX.Y.Z" (novo `IDM_ATUALIZAR`) acima de "Versão", só se `atualizacao_pronta()`. O clique chama `aplicar_atualizacao()`.
- Testes: parte pura (montar o texto "vX.Y.Z") em `tests/test_pet.c`.

## Decisões minhas (para conferir)
- Nunca troca sozinho.
- Balão aparece uma vez por execução; ao reabrir sem atualizar, a checagem refaz o ciclo e o balão volta.
- Duração do balão ~7 s.
- Item aparece sem emoji, no padrão do resto do menu.
