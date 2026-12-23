CONTROLE CLINICA EQUINA
Sistema interno de gestao para clinica de reproducao assistida de equinos
Versao inicial - C++17 + SQLite - Windows 10/11

COMO EXECUTAR
1. Instale o MSYS2: https://www.msys2.org/
2. Abra o terminal "MSYS2 UCRT64".
3. Instale compilador e SQLite:
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sqlite3
4. Adicione C:\msys64\ucrt64\bin ao PATH do Windows.
5. Feche e abra novamente o terminal/Prompt.
6. Clique duas vezes em INICIAR_NO_WINDOWS.bat.
O script compila o projeto e inicia o programa. A biblioteca BCrypt e nativa do Windows.

PRIMEIRO ACESSO
Usuario: admin
Senha inicial: Trocar@123
Altere a senha imediatamente pelo menu "8 - Alterar minha senha".
A senha e armazenada como hash PBKDF2-HMAC-SHA256 com salt aleatorio (200.000 iteracoes).

RECURSOS
- Autenticacao e perfis ADMIN, VETERINARIO e ATENDENTE.
- Cadastro de proprietarios.
- Cadastro de equinos vinculado ao proprietario.
- Registro de procedimentos reprodutivos, incluindo inseminacao, ultrassonografia,
  coleta e transferencia embrionaria.
- Historico de procedimentos por equino.
- Painel de totais.
- Trilha basica de auditoria de login/logout.
- Banco SQLite persistente em dados\clinica_equinos.db.

PERMISSOES (VERSAO INICIAL)
ADMIN: acesso geral e criacao de usuarios.
VETERINARIO: consulta/cadastro de equinos e registro de procedimentos.
ATENDENTE: cadastro/consulta de proprietarios e equinos.
As permissoes devem ser revistas e testadas conforme os processos reais da clinica.

BACKUP
Feche o sistema e copie periodicamente toda a pasta dados para um local seguro.
Nao mantenha a unica copia no mesmo computador.

LIMITACOES E SEGURANCA
Esta e uma base inicial funcional, nao um sistema clinico certificado ou pronto para
uso irrestrito com dados reais. Antes da implantacao, solicite revisao tecnica e
juridica, defina politica de acesso, backup externo, protecao do computador,
retencao de dados, consentimentos e conformidade com a LGPD.
O banco SQLite e local: esta versao nao oferece acesso simultaneo por varios
computadores, sincronizacao em rede, criptografia do arquivo do banco, recuperacao
de senha, bloqueio temporario progressivo ou exportacao de relatorios.
A trilha de auditoria e basica e nao registra todas as alteracoes.
Os campos e fluxos reprodutivos precisam ser validados pelo medico-veterinario
responsavel. O programa nao fornece diagnosticos nem recomenda condutas clinicas.

ESTRUTURA
Controle_Clinica_Equina/
  INICIAR_NO_WINDOWS.bat
  README.txt
  src/main.cpp
  dados/  (banco criado automaticamente)
  docs/ESCOPO_E_PROXIMOS_PASSOS.txt
