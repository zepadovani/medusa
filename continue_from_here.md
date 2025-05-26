Compilation for puredata in Windows should try to use Windows PD installation or, if absent, downloading the binary, unziping, and setting the pd.cmake variables to the specified paths. Having error by now (problem finding pd.lib).

Remove-Item -Recurse -Force .\build\
cmake -B build -G "Ninja" . 
cmake --build ./build --config Debug