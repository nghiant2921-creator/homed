/* src/python/module.c */
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "vm.h"

static PyObject *py_native_execute(PyObject *self, PyObject *args, PyObject *kwargs) {
    (void)self;
    const char *bytecode = NULL;
    Py_ssize_t bytecode_len = 0;
    PyObject *sensors_obj = Py_None;
    long long max_stack = 256;
    long long max_instructions = 100000;

    static char *kwlist[] = {"bytecode", "sensors", "max_stack", "max_instructions", NULL};

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "y#|OLL", kwlist,
            &bytecode, &bytecode_len, &sensors_obj, &max_stack, &max_instructions)) {
        return NULL;
    }

    if (max_stack <= 0 || max_instructions <= 0) {
        PyErr_SetString(PyExc_ValueError, "max_stack va max_instructions phai lon hon 0");
        return NULL;
    }

    int64_t sensors[SENSOR_COUNT] = {72, 72, 97, 97, 1, 15, 95, 0};
    if (sensors_obj != Py_None) {
        PyObject *seq = PySequence_Fast(sensors_obj, "sensors phai la list hoac tuple 8 so nguyen");
        if (!seq) return NULL;

        Py_ssize_t len = PySequence_Fast_GET_SIZE(seq);
        if (len != SENSOR_COUNT) {
            Py_DECREF(seq);
            PyErr_Format(PyExc_ValueError, "sensors phai co dung %d phan tu", SENSOR_COUNT);
            return NULL;
        }

        for (Py_ssize_t i = 0; i < SENSOR_COUNT; ++i) {
            PyObject *item = PySequence_Fast_GET_ITEM(seq, i);
            long long val = PyLong_AsLongLong(item);
            if (val == -1 && PyErr_Occurred()) {
                Py_DECREF(seq);
                return NULL;
            }
            sensors[i] = (int64_t)val;
        }
        Py_DECREF(seq);
    }

    PalliativeVmConfig cfg;
    cfg.max_stack = (size_t)max_stack;
    cfg.max_instructions = (uint64_t)max_instructions;

    PalliativeVmResult res;
    PalliativeVmError err;
    PalliativeVmStatus status = palliative_vm_execute(
        (const uint8_t *)bytecode, (size_t)bytecode_len, sensors, cfg, &res, &err
    );

    if (status != PALLIATIVE_VM_OK) {
        PyObject *exc_type = PyExc_RuntimeError;
        if (status == PALLIATIVE_VM_ERR_INVALID_ARG ||
            status == PALLIATIVE_VM_ERR_BAD_OPCODE ||
            status == PALLIATIVE_VM_ERR_TRUNCATED_INS ||
            status == PALLIATIVE_VM_ERR_BAD_JUMP ||
            status == PALLIATIVE_VM_ERR_INVALID_SENSOR) {
            exc_type = PyExc_ValueError;
        } else if (status == PALLIATIVE_VM_ERR_DIV_ZERO) {
            exc_type = PyExc_ZeroDivisionError;
        } else if (status == PALLIATIVE_VM_ERR_ARITH_OVERFLOW) {
            exc_type = PyExc_OverflowError;
        } else if (status == PALLIATIVE_VM_ERR_OUT_OF_MEMORY) {
            exc_type = PyExc_MemoryError;
        }
        PyErr_Format(exc_type, "[offset %zu] %s", err.byte_offset, err.message);
        return NULL;
    }

    PyObject *py_alerts = PyList_New((Py_ssize_t)res.count);
    if (!py_alerts) {
        palliative_vm_result_free(&res);
        return NULL;
    }

    for (size_t i = 0; i < res.count; ++i) {
        PyObject *num = PyLong_FromLongLong((long long)res.alerts[i]);
        if (!num) {
            Py_DECREF(py_alerts);
            palliative_vm_result_free(&res);
            return NULL;
        }
        PyList_SET_ITEM(py_alerts, (Py_ssize_t)i, num);
    }

    palliative_vm_result_free(&res);
    return py_alerts;
}

static PyMethodDef NativeMethods[] = {
    {
        "execute",
        (PyCFunction)(void (*)(void))py_native_execute,
        METH_VARARGS | METH_KEYWORDS,
        "Thuc thi bytecode phac do cham soc giam nhe trong loi C."
    },
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef native_module = {
    PyModuleDef_HEAD_INIT,
    "_native",
    "Loi may ao C toc do cao cho he thong Home/Community Palliative Care",
    -1,
    NativeMethods
};

PyMODINIT_FUNC PyInit__native(void) {
    return PyModule_Create(&native_module);
}