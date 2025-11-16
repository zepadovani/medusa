# Guia de Teste de Build - Medusa PureData

## Pré-requisitos

1. **CMake** (versão 3.18 ou superior)
   ```bash
   cmake --version
   ```

2. **Compilador C++** com suporte a C++17
   - macOS: Xcode Command Line Tools
   - Linux: GCC ou Clang

3. **Pure Data** (opcional, mas recomendado para testes)
   - macOS: Baixar de https://puredata.info/downloads
   - Ou instalar via Homebrew: `brew install --cask pd`

---

## Passo 1: Limpar Build Anterior (se existir)

```bash
cd /Users/padovani/gdrive/meus_dev/contorchionist/medusa
rm -rf build
```

---

## Passo 2: Criar Diretório de Build

```bash
mkdir build
cd build
```

---

## Passo 3: Configurar o Projeto com CMake

### Opção A: Build Completo (todos os wrappers habilitados)
```bash
cmake ..
```

### Opção B: Build Apenas PureData (recomendado para teste inicial)
```bash
cmake .. -DBUILD_PD_WRAPPER=ON \
         -DBUILD_MAX_WRAPPER=OFF \
         -DBUILD_SC_WRAPPER=OFF \
         -DBUILD_PYTHON_WRAPPER=OFF
```

### Opção C: Build com Verbose (para debug)
```bash
cmake .. -DCMAKE_VERBOSE_MAKEFILE=ON
```

---

## Passo 4: Compilar

### Build Padrão
```bash
cmake --build .
```

### Build com Output Detalhado
```bash
cmake --build . --verbose
```

### Build em Paralelo (mais rápido)
```bash
cmake --build . -j$(nproc)  # Linux
cmake --build . -j$(sysctl -n hw.ncpu)  # macOS
```

---

## Passo 5: Verificar Outputs

### Verificar estrutura de diretórios
```bash
tree dist/  # se tree estiver instalado
# ou
ls -R dist/
```

### Estrutura esperada:
```
build/
├── dist/
│   ├── lib/
│   │   └── libSharedCore.dylib (macOS) ou .so (Linux)
│   └── puredata/
│       ├── rmsoverlap~.pd_darwin (macOS) ou .pd_linux (Linux)
│       ├── libSharedCore.dylib (copiado automaticamente)
│       └── help/ (se existir diretório help)
```

### Verificar external compilado
```bash
ls -lh dist/puredata/
file dist/puredata/rmsoverlap~.*
```

---

## Passo 6: Testar com Pure Data

### No macOS:
```bash
# Adicionar o caminho ao search path do Pd
pd -path /Users/padovani/gdrive/meus_dev/contorchionist/medusa/build/dist/puredata -verbose

# Ou copiar para o diretório de externals do Pd
cp -r dist/puredata/* ~/Documents/Pd/externals/
```

### No Linux:
```bash
pd -path /Users/padovani/gdrive/meus_dev/contorchionist/medusa/build/dist/puredata -verbose
```

### Testar no patch do Pd:
1. Abra Pure Data
2. Crie um novo patch
3. Crie um objeto: `[rmsoverlap~]`
4. Verifique se carrega sem erros no console

---

## Troubleshooting

### Erro: "pd.cmake not found"
```bash
# Verificar se o submódulo está inicializado
cd /Users/padovani/gdrive/meus_dev/contorchionist/medusa
git submodule update --init --recursive
```

### Erro: "SharedCore not found"
```bash
# Verificar se shared_core está sendo compilado
cmake .. -DCMAKE_VERBOSE_MAKEFILE=ON
cmake --build . --target SharedCore
```

### Erro: "m_pd.h not found"
```bash
# Verificar instalação do Pd
ls /Applications/Pd.app/Contents/Resources/src/m_pd.h

# Se não existir, CMake deve baixar automaticamente via FetchContent
```

### Erro de linking com SharedCore
```bash
# Verificar se a biblioteca foi copiada
ls -l build/dist/puredata/libSharedCore.*

# Verificar RPATH
otool -L build/dist/puredata/rmsoverlap~.pd_darwin  # macOS
ldd build/dist/puredata/rmsoverlap~.pd_linux        # Linux
```

---

## Build Modes

### Debug (para desenvolvimento)
```bash
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build .
```

### Release (otimizado)
```bash
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

### RelWithDebInfo (otimizado com símbolos de debug)
```bash
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build .
```

---

## Comandos Rápidos de Teste

```bash
# Test build completo (um comando)
cd /Users/padovani/gdrive/meus_dev/contorchionist/medusa && \
rm -rf build && \
mkdir build && \
cd build && \
cmake .. -DBUILD_PD_WRAPPER=ON && \
cmake --build . && \
ls -lh dist/puredata/
```

---

## Verificação de Sucesso

✅ Build bem-sucedido se você ver:
- `libSharedCore.dylib` (ou `.so`) em `dist/lib/`
- `rmsoverlap~.pd_darwin` (ou `.pd_linux`) em `dist/puredata/`
- `libSharedCore.dylib` copiado para `dist/puredata/`
- Sem erros de compilação ou linking
- Mensagem final: `[100%] Built target pd_rmsoverlap_tilde`

---

## Próximos Passos

1. Adicionar mais externals em `wrappers/pd/src/`
2. Criar help files em `wrappers/pd/help/`
3. Testar funcionalidade dentro do Pure Data
4. Adicionar mais processadores ao SharedCore

