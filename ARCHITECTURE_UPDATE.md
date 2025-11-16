# Atualização da Arquitetura do Medusa

## Resumo das Alterações

Atualizei a arquitetura do projeto **medusa** seguindo o padrão modular e robusto desenvolvido no **contorchionist_mac**. As principais melhorias incluem:

---

## 1. CMakeLists.txt Principal (`/medusa/CMakeLists.txt`)

### Mudanças Principais:

- **Opções de Build Modulares**: Adicionadas opções para controlar quais wrappers serão compilados:
  - `BUILD_PD_WRAPPER` (ON por padrão)
  - `BUILD_MAX_WRAPPER` (OFF)
  - `BUILD_SC_WRAPPER` (OFF)
  - `BUILD_PYTHON_WRAPPER` (OFF)
  - `BUILD_TESTS` (OFF)

- **Configurações de Plataforma**:
  - Detecção automática de arquitetura macOS (ARM64 vs x86_64)
  - Configuração de SDK macOS via `xcrun`
  - Verificação de headers libc++
  - Deployment target mínimo: macOS 10.13

- **Diretórios de Output Padronizados**:
  ```cmake
  PROJECT_DIST_DIR = build/dist
  PROJECT_LIB_DIR = build/dist/lib
  PROJECT_BIN_DIR = build/dist/bin
  PROJECT_TESTS_DIR = build/dist/tests
  ```

- **Funções Auxiliares Globais**:
  - `add_copy_dependency_command()`: Para copiar dependências individuais
  - `copy_core_libs_to_wrapper_dist()`: Para copiar a biblioteca SharedCore para os diretórios de distribuição dos wrappers

- **Configurações Modernas de C++**:
  - C++17 standard
  - Position Independent Code (PIC)
  - RPATH settings para macOS e Linux

---

## 2. SharedCore CMakeLists.txt (`/medusa/shared_core/CMakeLists.txt`)

### Melhorias:

- **Biblioteca Compartilhada**: Mudança de STATIC para SHARED library
- **Export Headers**: Geração automática de headers de exportação para símbolos
- **RPATH**: Configuração adequada para macOS (`@loader_path`) e Linux (`$ORIGIN`)
- **Instalação Completa**:
  - Targets de exportação
  - Config files para CMake (SharedCoreConfig.cmake)
  - Version files
  - Headers públicos
- **Descoberta Automática**: Todos os `.cpp` e `.h` são automaticamente incluídos (exceto os que começam com `_`)
- **Namespace**: `medusa::SharedCore` para evitar conflitos

---

## 3. Wrapper PureData (`/medusa/wrappers/pd/CMakeLists.txt`)

### Simplificação e Modernização:

- **Substituição Completa**: O arquivo anterior (364 linhas, muito complexo para Windows) foi substituído por uma versão mais limpa e modular (175 linhas)

- **Descoberta Automática de PureData**:
  - Busca local em caminhos comuns
  - FetchContent como fallback

- **Função Auxiliar `add_puredata_external()`**:
  - Automatiza criação de externals
  - Gerencia nomes com `~` e `.`
  - Adiciona automaticamente `pd_arg_parser.cpp`
  - Configura include paths
  - Faz link com SharedCore
  - Copia dependências

- **Descoberta Automática de Externals**:
  - Todos os `.cpp` em `src/` são automaticamente compilados como externals
  - Arquivos começando com `_` são ignorados

- **Cópia Automática de Help Files**:
  - Todo o diretório `help/` é copiado para o output

---

## 4. Utilitários PureData Aprimorados

### pd_arg_parser.h/cpp

Atualizados com suporte a **múltiplas flags alternativas**:

```cpp
// Antes (apenas uma flag):
args.get_float("window_size", 1024.0f);

// Agora (aceita múltiplas alternativas):
args.get_float("window_size winsize win", 1024.0f);
// Aceita @window_size, @winsize ou @win
```

Novos métodos:
- `split_flag_names()`: Divide string com nomes de flags
- `find_first_matching_flag()`: Retorna a primeira flag encontrada

---

## 5. Wrappers CMakeLists.txt (`/medusa/wrappers/CMakeLists.txt`)

Arquivo novo que gerencia condicionalmente os subdirectórios dos wrappers baseado nas opções de build.

---

## Vantagens da Nova Arquitetura

1. **Modularidade**: Fácil adicionar novos wrappers sem modificar código existente
2. **Multiplataforma**: Suporte robusto para macOS, Linux e Windows
3. **Manutenibilidade**: Código DRY (Don't Repeat Yourself) com funções auxiliares
4. **Descoberta Automática**: Novos externals são automaticamente detectados
5. **Flexibilidade**: Fácil habilitar/desabilitar componentes via opções CMake
6. **Profissionalismo**: Export headers, installation rules, package configs

---

## Como Usar

### Build Completo:
```bash
cd medusa
mkdir build && cd build
cmake ..
cmake --build .
```

### Build Apenas PureData:
```bash
cmake .. -DBUILD_PD_WRAPPER=ON \
         -DBUILD_MAX_WRAPPER=OFF \
         -DBUILD_SC_WRAPPER=OFF \
         -DBUILD_PYTHON_WRAPPER=OFF
cmake --build .
```

### Outputs:
- Externals PD: `build/dist/puredata/`
- Biblioteca SharedCore: `build/dist/lib/`
- Help files: `build/dist/puredata/`

---

## Arquivos Modificados

1. `/medusa/CMakeLists.txt` - Completamente reescrito
2. `/medusa/shared_core/CMakeLists.txt` - Completamente reescrito
3. `/medusa/wrappers/CMakeLists.txt` - Novo arquivo
4. `/medusa/wrappers/pd/CMakeLists.txt` - Completamente reescrito (backup em `.backup`)
5. `/medusa/wrappers/pd/utils/include/pd_arg_parser.h` - Atualizado
6. `/medusa/wrappers/pd/utils/src/pd_arg_parser.cpp` - Atualizado

---

## Próximos Passos Sugeridos

1. Testar compilação em diferentes plataformas
2. Adicionar mais utilitários conforme necessário (seguindo o padrão do contorchionist_mac)
3. Implementar wrappers para Max, SuperCollider e Python seguindo o mesmo padrão
4. Adicionar testes unitários
5. Documentar API do SharedCore

---

Data: 16 de novembro de 2025
