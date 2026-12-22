#include "py_core_types/py_function.h"
#include "py_core_types/py_core_types.h"

PyDaqIntf<daq::IFunction> declareIFunction(pybind11::module_ m)
{
    return wrapInterface<daq::IFunction>(m, "IFunction");
}

void defineIFunction(pybind11::module_ m, PyDaqIntf<daq::IFunction> cls)
{
    cls.doc() = "Holds a callback function with return value.";

    m.def("Function", [](const py::object& object) { return PyFunction_Create<PyConverter>(object); });

    cls.def("__call__",
        [](daq::IFunction* function, const py::args& args)
        {
            const auto funcObjPtr = daq::FunctionPtr::Borrow(function);
            daq::BaseObjectPtr params;
            if (args.size() == 1)
                params = pyObjectToBaseObject(args[0]);
            else if (args.size() > 1)
            {
                auto daqList = daq::List<daq::IBaseObject>();
                for (size_t i = 0; i < args.size(); i++)
                    daqList.pushBack(pyObjectToBaseObject(args[i]));
                params = daqList;
            }

            daq::BaseObjectPtr result;
            {
                py::gil_scoped_release release;
                daq::checkErrorInfo(funcObjPtr->call(params, &result));
            }

            return baseObjectToPyObject(result);
        });
}
