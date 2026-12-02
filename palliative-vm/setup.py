# setup.py
from setuptools import Extension, find_packages, setup

native_ext = Extension(
    name="palliative_vm._native",
    sources=[
        "src/core/value.c",
        "src/core/stack.c",
        "src/core/vm.c",
        "src/python/module.c",
    ],
    include_dirs=["src/core"],
    extra_compile_args=["-O3", "-std=c11", "-Wall", "-Wextra"],
)

setup(
    name="palliative-vm",
    version="0.1.0",
    packages=find_packages(include=["palliative_vm*"]),
    ext_modules=[native_ext],
)