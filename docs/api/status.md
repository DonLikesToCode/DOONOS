# Status values

Public operations return `doonos::Status`:

```cpp
enum class Status : uint8_t {
  ok,
  invalid_argument,
  not_configured,
  unsupported,
  capacity_exceeded,
  device_error
};
```

| Value | Meaning |
| --- | --- |
| `ok` | The operation completed |
| `invalid_argument` | A pointer, port, value, or configuration is invalid |
| `not_configured` | A required callback or resource is not installed |
| `unsupported` | The selected operation is not provided by the configured API |
| `capacity_exceeded` | A fixed-size task, motor, or record limit was reached |
| `device_error` | A device callback returned an invalid value or runtime check failed |

Check each status-returning operation before using its output. Boolean and
scalar accessors return values directly.
