# Gerenciamento de Salas — POLI-UPE

## Sobre o projeto

O Gerenciamento de Salas é um projeto acadêmico desenvolvido na disciplina de Programação Imperativa da POLI-UPE.

O objetivo é desenvolver um software em linguagem C para auxiliar no controle e na alocação de salas e laboratórios da instituição, tornando o processo mais organizado e eficiente.

Atualmente, esse controle é realizado por meio de planilhas eletrônicas. A proposta é desenvolver uma solução local que facilite o gerenciamento dos ambientes, a consulta de disponibilidades e a prevenção de conflitos de alocação.

## Objetivos

- Organizar o cadastro dos ambientes.
- Facilitar o gerenciamento das alocações.
- Permitir consultas sobre ocupação e disponibilidade.
- Armazenar os dados localmente.
- Reduzir erros e tornar o processo de gestão mais eficiente.

## Tecnologias

- Linguagem C.
- Arquivos locais para persistência de dados.
- Biblioteca gráfica a definir após avaliação técnica.

## Equipe

- Heloísa Paiva do Nascimento
- Grazielle Macedo Santana
- Laura Oliveira Fernandes da Costa
- Sofia Martins Pereira da Motta
- Maria Alice Lima de Menezes

## Status do projeto

Em desenvolvimento.

Os requisitos, as funcionalidades e a arquitetura estão sendo definidos a partir do levantamento das necessidades de gestão de ambientes da POLI-UPE.

## Como executar

As instruções de compilação e execução serão adicionadas após a definição da estrutura final do projeto.

### Configurar pacote Windows

No MSYS2 UCRT64, após compilar `bin/programa.exe`, copie o leitor de PDF e as
DLLs do UCRT64 para a pasta do aplicativo:

```bash
mkdir -p bin/pdftotext
ldd bin/programa.exe | grep -oE '/ucrt64/bin[^ ]+\.dll' | sort -u |
  while IFS= read -r dll; do cp -n "$dll" bin/; done
cp /ucrt64/bin/pdftotext.exe bin/pdftotext/
ldd bin/pdftotext/pdftotext.exe | grep -oE '/ucrt64/bin[^ ]+\.dll' | sort -u |
  while IFS= read -r dll; do cp -n "$dll" bin/pdftotext/; done
```

Distribua a pasta `bin` mantendo `pdftotext` dentro dela. No Windows, o
aplicativo procura `pdftotext/pdftotext.exe` relativo ao próprio executável;
em outros sistemas, continua usando `pdftotext` pelo `PATH`.

## Licença

O licenciamento deste projeto ainda será definido pela equipe, considerando as orientações da instituição.


