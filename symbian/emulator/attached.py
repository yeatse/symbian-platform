"""Runs applications in an already running EKA2L1 through its control API.

The attached frontend owns its device, firmware and data root. This module
only builds the project, installs its SIS through the frontend's installer and
reports the guest outcome; it neither copies firmware nor starts a process.
"""

import json
import tempfile
import time
import tomllib
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

from symbian.status import Code, StatusError


class Client:
    """Synchronous client for the EKA2L1 `/v1` HTTP control API.

    Args:
        base: Control listener, e.g. http://127.0.0.1:8767.
    """

    def __init__(self, base: str):
        parsed = urllib.parse.urlsplit(base)
        if parsed.scheme != "http" or not parsed.netloc:
            raise StatusError(
                Code.INVALID_ARGUMENT,
                f"Expected an http:// control URL: {base}",
            )
        self.base = base.rstrip("/")

    def request(
        self,
        method: str,
        path: str,
        body: dict | bytes | None = None,
        *,
        query: dict | None = None,
        timeout: float = 30,
    ) -> tuple[bytes, dict]:
        """Returns the raw body and headers; raises on HTTP errors."""
        url = f"{self.base}/v1/{path}"
        if query:
            url += "?" + urllib.parse.urlencode(query)
        headers = {}
        data = None
        if isinstance(body, bytes):
            data = body
            headers["Content-Type"] = "application/octet-stream"
        elif body is not None:
            data = json.dumps(body).encode()
            headers["Content-Type"] = "application/json"
        request = urllib.request.Request(
            url, data=data, method=method, headers=headers
        )
        try:
            with urllib.request.urlopen(request, timeout=timeout) as response:
                return response.read(), dict(response.headers)
        except urllib.error.HTTPError as error:
            try:
                detail = json.loads(error.read())["error"]
                message = f"{detail['code']}: {detail['message']}"
            except (ValueError, KeyError, TypeError):
                message = error.reason
            code = {
                404: Code.NOT_FOUND,
                409: Code.FAILED_PRECONDITION,
                422: Code.FAILED_PRECONDITION,
                503: Code.UNAVAILABLE,
                504: Code.DEADLINE_EXCEEDED,
            }.get(error.code, Code.INTERNAL)
            raise StatusError(
                code, f"{method} /v1/{path}: {message}"
            ) from error
        except (urllib.error.URLError, OSError) as error:
            raise StatusError(
                Code.UNAVAILABLE, f"EKA2L1 control {self.base}: {error}"
            ) from error

    def json(self, method: str, path: str, body=None, **kwargs) -> dict:
        data, _ = self.request(method, path, body, **kwargs)
        return json.loads(data)


def _project_inputs(project: Path):
    """Returns name, UID3 and compiler/linker selected by the project."""
    from symbian.project.configuration import ProjectConfiguration
    from symbian.project.sdk import AppSdk, discover_sdk

    if (project / "symbian-project.json").is_file():
        sdk = ProjectConfiguration.load(project).sdk
    elif (project / "sdk-location.json").is_file():
        location = Path(
            json.loads((project / "sdk-location.json").read_text())["sdk"]
        )
        if not location.is_absolute():
            location = (project / location).resolve()
        sdk = AppSdk.load(discover_sdk(location))
    else:
        sdk = AppSdk.load(discover_sdk())
    manifest = tomllib.loads((project / "symbian.toml").read_text())
    if "package" not in manifest:
        raise StatusError(
            Code.FAILED_PRECONDITION,
            "Attached runs install a SIS; add a [package] table to "
            "symbian.toml",
        )
    options = manifest["project"]
    return options["name"], options["uid3"], str(sdk.compiler), str(sdk.linker)


def _z_drive(status: dict) -> Path | None:
    """Locates the frontend's drive Z when it shares this host."""
    documents = status.get("documents")
    code = (status.get("device") or {}).get("code")
    if not documents or not code:
        return None
    path = Path(documents) / "data/drives/z" / code.lower()
    return path if path.is_dir() else None


def _wait_exit(client: Client, timeout: float | None) -> dict:
    """Polls until the launched session leaves the running state."""
    deadline = None if timeout is None else time.monotonic() + timeout
    while True:
        chunk = 60.0
        if deadline is not None:
            chunk = min(chunk, max(0.0, deadline - time.monotonic()))
        try:
            client.json(
                "POST",
                "wait",
                {"until": "exited", "timeoutMs": int(chunk * 1000)},
                timeout=chunk + 30,
            )
            return client.json("GET", "session")
        except StatusError as error:
            if error.code != Code.DEADLINE_EXCEEDED:
                raise
        if deadline is not None and time.monotonic() >= deadline:
            return client.json("GET", "session")


def run(
    project: Path,
    control: str,
    *,
    timeout: float | None = None,
    settle: float = 20,
) -> dict:
    """Builds, installs and launches an app in the attached emulator.

    Args:
        project: Application project with a [package] table.
        control: Base URL of the frontend's control listener.
        timeout: Seconds to wait for the app to exit, or None to wait until
            it exits or the caller is interrupted. On timeout the app is closed
            and a still-running app counts as success.
        settle: Seconds after launch before the evidence screenshot.

    Returns:
        Run directory, session state and guest exit record.
    """
    from symbian import toolchain
    from symbian.packaging import package

    project = project.resolve()
    client = Client(control)
    status = client.json("GET", "status")
    if not status.get("started") or not status.get("device"):
        raise StatusError(
            Code.FAILED_PRECONDITION, f"No device is booted at {control}"
        )
    name, uid, compiler, linker = _project_inputs(project)
    build = project / ".symbian/build"
    z_drive = _z_drive(status)
    toolchain.build(
        project,
        build,
        compiler,
        linker,
        cmake_variables=(
            {"SYMBIAN_GRAPHICS_FIRMWARE_DIR": str(z_drive)} if z_drive else None
        ),
    )
    output = project / ".symbian/runs"
    output.mkdir(parents=True, exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix="attached-", dir=output))
    packaged = package(project, build / f"{name}.exe", directory / "package")
    sis = Path(packaged["artifact"])
    _, headers = client.request("GET", "log", query={"tail": "1"})
    log_offset = headers.get("X-Log-Offset", "0")
    staged = f"docs:/symbian-runs/{directory.name}/{sis.name}"
    uploaded = client.json(
        "PUT", "files", sis.read_bytes(), query={"path": staged}
    )
    record = {
        "schema": "symbian.attached-launch/v1",
        "control": control,
        "device": status["device"],
        "application": {"project": str(project), "name": name, "uid3": uid},
        "package": str(sis),
    }
    try:
        record["install"] = client.json(
            "POST", "apps", {"path": uploaded["hostPath"]}, timeout=300
        )
    finally:
        client.request("DELETE", "files", query={"path": staged})
    session = client.json(
        "POST", f"apps/{uid:#x}/launch", {"timeoutMs": 30000}, timeout=60
    )
    record["launch"] = session
    try:
        time.sleep(settle)
        try:
            png, _ = client.request("GET", "screenshot")
            (directory / "screenshot.png").write_bytes(png)
        except StatusError as error:
            record["screenshot_error"] = str(error)
        session = _wait_exit(client, None if timeout is None else timeout)
    except KeyboardInterrupt:
        client.request("DELETE", "session")
        raise
    finally:
        log, _ = client.request("GET", "log", query={"since": log_offset})
        (directory / "emulator.log").write_bytes(log)
    if session.get("state") == "running":
        session = client.json("DELETE", "session")
        record["closed_after_timeout"] = True
    record["session"] = session
    (directory / "launch.json").write_text(json.dumps(record, indent=2) + "\n")
    fatal = (session.get("lastExit") or {}).get("fatal")
    if session.get("state") == "crashed" or fatal:
        raise StatusError(
            Code.FAILED_PRECONDITION,
            f"Guest {name} panicked {fatal}; evidence: {directory}",
        )
    return {"run": str(directory), "session": session}
