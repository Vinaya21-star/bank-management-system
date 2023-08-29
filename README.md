# Bank management system

A command-line program that opens accounts, moves money and keeps its data
after a restart. Work in progress.

## Build and test

```bash
cmake -B build -DASAN=ON && cmake --build build && ctest --test-dir build --output-on-failure
```
