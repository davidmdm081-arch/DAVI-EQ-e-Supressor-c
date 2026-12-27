# DAVI EQ e Supressor (protótipo 0.4)

## 1. Gerar os instaladores
Opção A (GitHub): envie a pasta para um repositório privado; em Actions, baixe os
artefatos `windows` e `mac`.

Opção B (no computador):

    cmake -B build            (no Windows: cmake -B build -A x64; no Mac: acrescente -DCMAKE_BUILD_TYPE=Release)
    cmake --build build --config Release

Depois, abra `installer/windows.iss` no Inno Setup, ou rode `sh installer/mac.sh`.

## 2. Ativação
O usuário digita o e-mail e o plugin é liberado. Não há chave.

## Limites
- Qualquer e-mail em formato válido ativa: isso é um cadastro local, não proteção contra cópia.
- O e-mail fica salvo só no computador do usuário; você não o recebe.
- A análise "IA" é estatística, não um modelo treinado.
- Instaladores sem assinatura digital geram avisos no Windows e no macOS.
- Confira a licença do JUCE antes de vender.
