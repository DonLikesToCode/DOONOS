# Status

```cpp
namespace doonos {

enum class Status : uint8_t {
  ok,
  invalid_argument,
  not_configured,
  unsupported,
  capacity_exceeded,
  device_error
};

}
```

## values

| value | meaning |
| --- | --- |
| `Status::ok` | operation completed successfully |
| `Status::invalid_argument` | null pointer, invalid port, out-of-range value, or invalid configuration |
| `Status::not_configured` | no I/O backend or required callback was installed |
| `Status::unsupported` | valid request has no implementation in the current backend or frontend |
| `Status::capacity_exceeded` | a fixed scheduler or motor-group slot limit was reached |
| `Status::device_error` | a callback or device returned a non-finite smart-sensor value |

Status is returned by public operations that communicate with the backend or
validate configuration. Boolean accessors and scalar getter methods do not
return status.
