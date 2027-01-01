# Settings of an administrator

An administrator can lock the settings of the client on many computers. The
user sees these settings in the options, but cannot change them.

## What you can lock

- Each [option](files.md#options). Use the same names and values. For a
  setting with `yes` and `no`, you can also write `on` and `off`.
- `gateway`, the address of the [gateway](windows.md#connect-with-a-code).

A locked setting has priority over the command line, the saved computers, the
connection files and the settings file.

If `full-screen` is locked, the user can still change to full screen and back
during a connection. The access key of the gateway cannot be in a policy,
because all users of the computer can read the policy. The client does not
send a saved access key to a different gateway.

## Where to put the settings

| System | Place |
| --- | --- |
| Windows | Group Policy, or `HKEY_LOCAL_MACHINE\Software\Policies\SolidVNC\Client` |
| Windows, for one user | Group Policy, or `HKEY_CURRENT_USER\Software\Policies\SolidVNC\Client` |
| macOS | A profile with the domain `com.solidvnc.client` |
| Linux | `/etc/solidvnc/policy/client.conf` |

The [core](https://github.com/solidvnc/core/blob/main/docs/policy.md) gives the
details of these places. DOS and the classic Mac OS have no such settings.

This is an example for Linux:

```
# Keep the data of the company on its computers.
clipboard = off
files = off
require-256-bit = on
gateway = gateway.example.com
```

## Group Policy

The command-line program makes the files for the Group Policy editor:

```bat
mkdir policy
solidvnc-cli --policy-files policy
```

Copy the contents of the directory to `C:\Windows\PolicyDefinitions`. In a
domain, use the central store. The settings are then in "Administrative
Templates", "SolidVNC Client".

## Errors

If a policy has an unknown name or a wrong value, the programs do not start.
They show the name of the policy. If they continued, a small error could remove
a limit without a sign.
