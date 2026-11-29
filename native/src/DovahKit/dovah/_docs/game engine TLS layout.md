
# Thread-local storage layout

## For TESV.exe

Offsets refer to:

```x86
MOV EAX, DWORD PT RDS:[<g_TlsIndexPtr>]
MOV ECX, DWORD PTR FS:[2C]
MOV EAX, DWORD PTR DS:[ECX+EAX*4]
MOV EDX, DWORD PTR DS:[EAX+4AC]
MOV <size> PTR DS:[EAX+<offset>], <value>
```

| Offset | Type | Meaning |
| -: | :- | :- |
| 2E8 | `bool` | Data load is in progress? |
| 2E9 | `bool` | Plug-in hot-load (`HotLoadPlugin`) is in progress? |
| 2EA | ?
| 2EB | `bool` | Record load is in progress (`TESDataHandler::sub004401B0` is running) |
| 2EC | `bool` | Unknown. If true, all refs are forced to persistent on load. |
| 334 | `uint32_t` | Unknown. Flags mask. If bit 2 is true, the function that loads records will never create new refs; only apply overrides. |
| 4AC | `uint32_t` | Unknown. |

