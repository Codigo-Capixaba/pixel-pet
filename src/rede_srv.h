#ifndef REDE_SRV_H
#define REDE_SRV_H

/* Relay embutido: serve uma única sala (a do convite) pra quem está na rede local (docs/rede.md). */

/* Começa a escutar numa porta livre. Devolve a porta (0 se falhou) e o IPv4 local em `ip`.
   Só recusa se a máquina não tiver endereço de rede privado. */
int  rede_srv_iniciar(const char sala[33], char ip[16]);
void rede_srv_parar(void);
int  rede_srv_ativo(void);

#endif
