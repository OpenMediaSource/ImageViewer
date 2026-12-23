#!/usr/bin/env python3
"""把 GitHub 上已发布的 Release（含二进制附件）同步到 Gitee 镜像仓库。

设计要点（说明见 doc/build-guide.md「Gitee 镜像发版」）：

* 幂等：同名且 size 一致的附件直接跳过；size 不一致时先删后传，可反复重跑。
* 容量：Gitee 单仓附件总量上限 1G，上传前按预计总量先清理旧版本预留空间；
  上传后只保留最近 --keep 个版本的二进制，始终保护当前同步/回填的发行版。
* 不依赖镜像同步时序：Gitee 仓库镜像只同步分支/标签/提交且最短触发间隔 5 分钟，
  所以 tag 没到 Gitee 时，等待镜像，必要时用 GitHub tag 指向的 commit 建发行版。

只用标准库实现，GitHub Actions 与本地/云主机都能直接跑（无需 pip install）。

用法::

    export GITEE_TOKEN=xxx
    python .github/scripts/sync_gitee_release.py --tag v1.2.0 --assets-dir dist --keep 5
    python .github/scripts/sync_gitee_release.py --tag v1.1.0 --dry-run

环境变量：
    GITEE_TOKEN      Gitee 私人令牌，需 projects 读写权限（必需）
    GITEE_OWNER      Gitee 组织/用户名，默认 OpenMedia
    GITEE_REPO       Gitee 仓库名，默认 ImageViewer
    GH_TOKEN/GITHUB_TOKEN  可选，读取 GitHub Release 元信息（公开仓可省略，用于提高限额）
    GH_REPO          GitHub 仓库，默认 OpenMediaSource/ImageViewer
"""

import argparse
import json
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
from datetime import datetime, timezone
from pathlib import Path

GITEE_API = "https://gitee.com/api/v5"
GITHUB_API = "https://api.github.com"
DEFAULT_MAX_BYTES = 1_000_000_000
TAG_VERSION_RE = re.compile(r"^v?(\d+)\.(\d+)\.(\d+)$")

# 归档标记：出现即认为已经改写过正文，避免每次同步重复追加。
ARCHIVE_MARKER = "<!-- gitee-mirror-archived -->"
BINARY_SUFFIXES = (".zip", ".tar.gz", ".tgz", ".7z", ".dmg", ".exe")

TOKEN = os.environ.get("GITEE_TOKEN", "")
GITEE_OWNER = os.environ.get("GITEE_OWNER", "OpenMedia")
GITEE_REPO = os.environ.get("GITEE_REPO", "ImageViewer")
GH_REPO = os.environ.get("GH_REPO", "OpenMediaSource/ImageViewer")
GH_TOKEN = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN") or ""

REPO_PATH = "/repos/{}/{}".format(GITEE_OWNER, GITEE_REPO)


def log(message):
    print(message, flush=True)


class ApiError(RuntimeError):
    def __init__(self, method, path, status, body):
        self.status = status
        self.body = body
        super().__init__("{} {} -> HTTP {}: {}".format(method, path, status, body[:400]))


def _open(url, method="GET", data=None, headers=None, timeout=300):
    request = urllib.request.Request(url, data=data, method=method, headers=dict(headers or {}))
    try:
        with urllib.request.urlopen(request, timeout=timeout) as response:
            return response.status, response.read()
    except urllib.error.HTTPError as exc:
        return exc.code, exc.read()


def _multipart(fields, file_field, file_name, content):
    """手工拼 multipart/form-data：标准库没有现成的，Gitee 只接受这一种上传形式。"""
    boundary = "----gitee-mirror-" + uuid.uuid4().hex
    chunks = []
    for key, value in fields.items():
        chunks.append(
            '--{}\r\nContent-Disposition: form-data; name="{}"\r\n\r\n{}\r\n'.format(
                boundary, key, value
            ).encode("utf-8")
        )
    chunks.append(
        '--{}\r\nContent-Disposition: form-data; name="{}"; filename="{}"\r\n'
        "Content-Type: application/octet-stream\r\n\r\n".format(boundary, file_field, file_name).encode(
            "utf-8"
        )
    )
    chunks.append(content)
    chunks.append("\r\n--{}--\r\n".format(boundary).encode("utf-8"))
    return b"".join(chunks), "multipart/form-data; boundary=" + boundary


def gitee(method, path, params=None, form=None, upload=None, timeout=300, allow=(200, 201, 204)):
    """调用 Gitee OpenAPI；token 只出现在请求里，日志不打印 URL（避免泄进 Actions 日志）。"""
    query = dict(params or {})
    query["access_token"] = TOKEN
    url = "{}{}?{}".format(GITEE_API, path, urllib.parse.urlencode(query))

    body, headers = None, {}
    if upload is not None:
        file_name, content = upload
        body, content_type = _multipart({}, "file", file_name, content)
        headers["Content-Type"] = content_type
    elif form is not None:
        body = urllib.parse.urlencode(form).encode("utf-8")
        headers["Content-Type"] = "application/x-www-form-urlencoded"

    status, raw = _open(url, method, body, headers, timeout)
    if status not in allow:
        raise ApiError(method, path, status, raw.decode("utf-8", "replace"))
    if not raw:
        return None
    try:
        return json.loads(raw)
    except ValueError:
        return raw.decode("utf-8", "replace")


def github(method, path):
    headers = {
        "Accept": "application/vnd.github+json",
        "User-Agent": "imageviewer-gitee-mirror",
    }
    if GH_TOKEN:
        headers["Authorization"] = "Bearer " + GH_TOKEN
    status, raw = _open(GITHUB_API + path, method, None, headers, 60)
    if status >= 300:
        raise ApiError(method, path, status, raw.decode("utf-8", "replace"))
    return json.loads(raw)


def retry(what, func, attempts=3, delay=5):
    """Gitee 侧偶发 5xx / 限流很常见；只对可重试错误退避重试，4xx 直接失败。"""
    last = None
    for index in range(1, attempts + 1):
        try:
            return func()
        except ApiError as exc:
            if exc.status < 500 and exc.status != 429:
                raise
            last = exc
        except (urllib.error.URLError, TimeoutError, OSError) as exc:
            last = exc
        log("  ! {} 第 {}/{} 次失败：{}".format(what, index, attempts, last))
        if index < attempts:
            time.sleep(delay * (3 ** (index - 1)))
    raise RuntimeError("{} 连续 {} 次失败：{}".format(what, attempts, last))


def fetch_github_release(tag):
    release = github("GET", "/repos/{}/releases/tags/{}".format(GH_REPO, tag))
    if release.get("draft"):
        raise RuntimeError("GitHub 上 {} 仍是 draft，正式发布后再同步".format(tag))
    return release


def github_tag_commit(tag):
    """tag 可能是轻量标签，也可能指向 annotated tag 对象，逐层剥到 commit。"""
    ref = github("GET", "/repos/{}/git/ref/tags/{}".format(GH_REPO, tag))
    obj = ref["object"]
    if obj.get("type") == "tag":
        obj = github("GET", "/repos/{}/git/tags/{}".format(GH_REPO, obj["sha"]))["object"]
    return obj["sha"]


def gitee_has_tag(tag):
    page = 1
    while True:
        tags = gitee("GET", REPO_PATH + "/tags", {"per_page": 100, "page": page})
        if not isinstance(tags, list) or not tags:
            return False
        if any(item.get("name") == tag for item in tags):
            return True
        if len(tags) < 100:
            return False
        page += 1


def wait_for_tag(tag, seconds):
    if gitee_has_tag(tag):
        return True
    if seconds <= 0:
        return False
    log("Gitee 上还没有 tag {}，等待镜像同步（最多 {}s）……".format(tag, seconds))
    deadline = time.time() + seconds
    while time.time() < deadline:
        time.sleep(30)
        if gitee_has_tag(tag):
            log("tag {} 已同步到 Gitee".format(tag))
            return True
    return False


def build_body(release, keep):
    original = (release.get("body") or "").strip()
    footer = (
        "\n\n---\n\n"
        "**国内镜像**：本发行版由 GitHub 自动同步，六个平台绿色包见下方附件，"
        "校验值见 `SHA256SUMS.txt`。\n\n"
        "**历史版本**：Gitee 仅保留最近 {} 个版本的二进制，更早版本请到 "
        "[GitHub Releases](https://github.com/{}/releases) 下载。\n\n"
        "本仓为国内镜像，内容以 GitHub 为准。"
    ).format(keep, GH_REPO)
    return (original + footer).strip()


def ensure_release(tag, name, body, prerelease, commit):
    existing = None
    try:
        existing = gitee("GET", REPO_PATH + "/releases/tags/" + tag)
    except ApiError as exc:
        if exc.status != 404:
            raise
    if existing:
        log("发行版已存在（id={}），复用并补齐附件".format(existing["id"]))
        return existing

    form = {
        "tag_name": tag,
        "name": name,
        "body": body,
        "prerelease": "true" if prerelease else "false",
    }
    if commit:
        form["target_commitish"] = commit
    try:
        release = retry("创建 Gitee 发行版 {}".format(tag), lambda: gitee("POST", REPO_PATH + "/releases", form=form))
    except ApiError as exc:
        # 镜像还没把 tag 拉过来时，建发行版可能因为“tag 不存在”被拒；
        # 先按 GitHub 的 commit 补一个 tag，再重试一次（仍失败就把原始错误抛回去）。
        if exc.status not in (400, 404, 409, 422):
            raise
        log("创建发行版失败（HTTP {}），尝试先补 tag {} 再重试".format(exc.status, tag))
        try:
            gitee("POST", REPO_PATH + "/tags", form={"refs": commit, "tag_name": tag})
        except ApiError as tag_exc:
            log("补 tag 失败（HTTP {}），放弃".format(tag_exc.status))
            raise exc
        release = retry("创建 Gitee 发行版 {}".format(tag), lambda: gitee("POST", REPO_PATH + "/releases", form=form))
    log("已创建发行版 id={} tag={}".format(release["id"], tag))
    return release


def list_attachments(release_id):
    files = gitee("GET", "{}/releases/{}/attach_files".format(REPO_PATH, release_id), {"per_page": 100})
    if isinstance(files, dict):
        for key in ("attach_files", "files", "data"):
            if isinstance(files.get(key), list):
                return files[key]
        return []
    return files or []


def sync_assets(release_id, assets, dry_run):
    existing = {item.get("name"): item for item in list_attachments(release_id)}
    uploaded = 0
    for path in assets:
        name = path.name
        size = path.stat().st_size
        current = existing.get(name)
        if current is not None:
            current_size = current.get("size")
            if current_size is None or int(current_size) == size:
                log("  = 跳过 {}（已在 Gitee）".format(name))
                continue
            log("  ~ {} 大小不一致（{} != {}），删除重传".format(name, current_size, size))
            if not dry_run:
                retry(
                    "删除旧附件 " + name,
                    lambda cid=current["id"]: gitee(
                        "DELETE", "{}/releases/{}/attach_files/{}".format(REPO_PATH, release_id, cid)
                    ),
                )
        if dry_run:
            log("  + 将上传 {}（{:.1f} MB）".format(name, size / 1048576))
            continue
        content = path.read_bytes()
        retry(
            "上传 " + name,
            lambda: gitee(
                "POST",
                "{}/releases/{}/attach_files".format(REPO_PATH, release_id),
                upload=(name, content),
                timeout=900,
            ),
        )
        log("  + 已上传 {}（{:.1f} MB）".format(name, size / 1048576))
        uploaded += 1
    return uploaded


def verify_assets(release_id, assets):
    present = {item.get("name"): item.get("size") for item in list_attachments(release_id)}
    problems = []
    for path in assets:
        if path.name not in present:
            problems.append("缺少附件 " + path.name)
        elif present[path.name] is not None and int(present[path.name]) != path.stat().st_size:
            problems.append("附件大小不符 " + path.name)
    if problems:
        for item in problems:
            log("  ! " + item)
        raise RuntimeError("Gitee 附件校验失败，共 {} 项".format(len(problems)))
    log("附件校验通过：{} 个文件".format(len(assets)))


def list_all_releases():
    releases, page = [], 1
    while True:
        batch = gitee("GET", REPO_PATH + "/releases", {"per_page": 100, "page": page})
        if not isinstance(batch, list) or not batch:
            break
        releases.extend(batch)
        if len(batch) < 100:
            break
        page += 1
    return releases


def _created_at(item):
    """统一成 aware UTC：Gitee 的时间带 +08:00，混进 naive 值会让 sorted 直接抛 TypeError。"""
    raw = item.get("created_at") or ""
    try:
        value = datetime.fromisoformat(raw.replace("Z", "+00:00"))
    except ValueError:
        return datetime(1970, 1, 1, tzinfo=timezone.utc)
    if value.tzinfo is None:
        value = value.replace(tzinfo=timezone.utc)
    return value


def _release_order_key(item):
    """按语义版本号排序，非 vX.Y.Z 标签退回到创建时间。"""
    tag = item.get("tag_name") or ""
    match = TAG_VERSION_RE.match(tag)
    version = tuple(int(part) for part in match.groups()) if match else (0, 0, 0)
    return (1 if match else 0, version, _created_at(item))


def _attachment_size(item):
    try:
        return int(item.get("size") or 0)
    except (TypeError, ValueError):
        return 0


def _projected_release_bytes(release, current_id, target_sizes):
    attachments = release.get("attachments") or []
    if release.get("id") != current_id:
        return sum(_attachment_size(item) for item in attachments)
    retained = sum(
        _attachment_size(item)
        for item in attachments
        if item.get("name") not in target_sizes
    )
    return retained + sum(target_sizes.values())


def plan_prune(releases, current_id, target_sizes, keep, max_bytes, enforce_keep):
    """返回 (待清理列表, 清理后预计字节数)，不发起任何写请求。"""
    ordered = sorted(releases, key=_release_order_key, reverse=True)
    total = sum(
        _projected_release_bytes(release, current_id, target_sizes)
        for release in ordered
    )
    if not any(release.get("id") == current_id for release in ordered):
        total += sum(target_sizes.values())

    plan = []
    for index in range(len(ordered) - 1, -1, -1):
        release = ordered[index]
        if release.get("id") == current_id:
            continue
        over_quota = total > max_bytes
        over_keep = enforce_keep and index >= keep
        if not (over_quota or over_keep):
            continue
        binaries = [
            item
            for item in release.get("attachments") or []
            if (item.get("name") or "").lower().endswith(BINARY_SUFFIXES)
        ]
        if not binaries:
            continue
        plan.append((release, binaries))
        total -= sum(_attachment_size(item) for item in binaries)
    return plan, total


def prune(keep, current_id, target_sizes, max_bytes, enforce_keep, dry_run, current_tag=None):
    """上传前按容量预算清理，或上传后按版本保留策略归档旧版本二进制。"""
    releases = list_all_releases()
    for release in releases:
        release["attachments"] = list_attachments(release["id"])
    if current_tag and not any(release.get("id") == current_id for release in releases):
        releases.append(
            {
                "id": current_id,
                "tag_name": current_tag,
                "name": current_tag,
                "created_at": datetime.now(timezone.utc).isoformat(),
                "attachments": [
                    {"id": -(index + 1), "name": name, "size": size}
                    for index, (name, size) in enumerate(sorted(target_sizes.items()))
                ],
            }
        )

    plan, remaining = plan_prune(
        releases,
        current_id,
        target_sizes,
        keep,
        max_bytes,
        enforce_keep,
    )
    mode = "版本保留" if enforce_keep else "容量预留"
    log(
        "{}：Gitee 现有 {} 个发行版，计划清理 {} 个旧版本的二进制，清理后预计 {:.1f} MB / 上限 {:.1f} MB".format(
            mode, len(releases), len(plan), remaining / 1048576, max_bytes / 1048576
        )
    )
    if remaining > max_bytes:
        for release, binaries in plan:
            log(
                "  ! 仍需清理 {} 的 {} 个附件（{:.1f} MB）".format(
                    release.get("tag_name", "?"),
                    len(binaries),
                    sum(_attachment_size(item) for item in binaries) / 1048576,
                )
            )
        raise RuntimeError(
            "清理后发行版附件预计仍需 {:.1f} MB，超过上限 {:.1f} MB；"
            "请调高 --max-bytes（若 Gitee 配额已提升）或先人工处理 Gitee 附件".format(
                remaining / 1048576, max_bytes / 1048576
            )
        )

    for release, binaries in plan:
        tag = release.get("tag_name", "?")
        if dry_run:
            log(
                "  - 将清理 {} 的 {} 个附件（{:.1f} MB）".format(
                    tag, len(binaries), sum(_attachment_size(item) for item in binaries) / 1048576
                )
            )
            continue
        for item in binaries:
            retry(
                "删除归档附件 " + (item.get("name") or ""),
                lambda rid=release["id"], aid=item["id"]: gitee(
                    "DELETE", "{}/releases/{}/attach_files/{}".format(REPO_PATH, rid, aid)
                ),
            )
            log("  - 已删除 {} / {}".format(tag, item.get("name")))
        _append_archive_note(release)


def _append_archive_note(release):
    body = release.get("body") or ""
    if ARCHIVE_MARKER in body:
        return
    note = (
        "\n\n---\n\n{}**该版本的二进制已归档**：为控制 Gitee 附件容量，本版本的绿色包已从 Gitee "
        "移除，请到 [GitHub Releases](https://github.com/{}/releases/tag/{}) 下载。"
    ).format(ARCHIVE_MARKER, GH_REPO, release.get("tag_name", ""))
    try:
        gitee(
            "PATCH",
            "{}/releases/{}".format(REPO_PATH, release["id"]),
            form={
                "tag_name": release.get("tag_name", ""),
                "name": release.get("name") or release.get("tag_name", ""),
                "body": body + note,
            },
        )
    except ApiError as exc:
        # 编辑发行版接口未必对所有账号开放；失败不影响“包已归档”这一事实，只丢掉说明链接。
        log("  ! 追加归档说明失败（HTTP {}），请手工补一行说明".format(exc.status))


def collect_assets(assets_dir, release, dry_run):
    """优先用工作区里已下载的产物，缺失的再从 GitHub 下载，避免重复传输。"""
    target = Path(assets_dir)
    if not dry_run:
        target.mkdir(parents=True, exist_ok=True)
    files = []
    for asset in release.get("assets") or []:
        name = asset["name"]
        path = target / name
        if path.exists() and path.stat().st_size == asset["size"]:
            files.append(path)
            continue
        if dry_run:
            log("  ? 本地缺少 {}，实际运行时会从 GitHub 下载".format(name))
            continue
        retry("下载 " + name, lambda a=asset, p=path: _download_asset(a, p), attempts=3)
        files.append(path)
    if not files and not dry_run:
        raise RuntimeError("没有可同步的附件，检查 {} 是否为空".format(assets_dir))
    return files


def _download_asset(asset, path):
    url = asset.get("browser_download_url")
    if not url:
        raise RuntimeError("附件 {} 没有下载地址".format(asset.get("name")))
    headers = {"User-Agent": "imageviewer-gitee-mirror"}
    if GH_TOKEN:
        headers["Authorization"] = "Bearer " + GH_TOKEN
    status, raw = _open(url, "GET", None, headers, 900)
    if status != 200:
        raise ApiError("GET", url.split("/")[-1], status, "download failed")
    path.write_bytes(raw)
    log("  v 已下载 {}（{:.1f} MB）".format(path.name, len(raw) / 1048576))


def main():
    parser = argparse.ArgumentParser(description="把 GitHub Release 同步到 Gitee 镜像仓库")
    parser.add_argument("--tag", required=True, help="要同步的版本标签，例如 v1.2.0")
    parser.add_argument("--assets-dir", default="dist", help="本地已下载的附件目录，默认 dist")
    parser.add_argument("--keep", type=int, default=5, help="Gitee 上保留二进制的版本数量，默认 5")
    parser.add_argument(
        "--max-bytes",
        type=int,
        default=DEFAULT_MAX_BYTES,
        help="Gitee 发行版附件容量预算（字节），默认 1000000000",
    )
    parser.add_argument("--wait-tag", type=int, default=300, help="等 Gitee 镜像同步 tag 的最长秒数，默认 300，0 表示不等")
    parser.add_argument("--dry-run", action="store_true", help="只打印计划，不修改 Gitee")
    args = parser.parse_args()

    if not TOKEN and not args.dry_run:
        log("错误：缺少 GITEE_TOKEN（Gitee 私人令牌，需 projects 读写权限）")
        return 2
    if args.keep < 1:
        log("错误：--keep 至少为 1")
        return 2
    if args.max_bytes < 1:
        log("错误：--max-bytes 必须大于 0")
        return 2

    tag = args.tag
    log("== 同步 {} -> gitee.com/{}/{}（keep={}）{}".format(
        tag, GITEE_OWNER, GITEE_REPO, args.keep, "  [dry-run]" if args.dry_run else ""))

    release = fetch_github_release(tag)
    commit = retry("读取 GitHub tag 指向的 commit", lambda: github_tag_commit(tag))
    log("GitHub 发行版：{}（prerelease={}, commit={}）".format(
        release.get("name") or tag, bool(release.get("prerelease")), commit[:8]))

    has_gitee = bool(TOKEN)
    if not has_gitee:
        log("未提供 GITEE_TOKEN，dry-run 跳过 Gitee 侧查询，只展示 GitHub 侧计划")
    elif not wait_for_tag(tag, args.wait_tag):
        log("提示：Gitee 上仍未见 tag {}，将按 commit {} 直接创建发行版".format(tag, commit[:8]))

    body = build_body(release, args.keep)
    name = release.get("name") or "ImageViewer {}".format(tag)

    if args.dry_run:
        log("将创建/复用发行版：{}".format(name))
        planned = release.get("assets") or []
        planned_sizes = {
            item["name"]: _attachment_size(item)
            for item in planned
        }
        total = sum(planned_sizes.values())
        log("附件清单（{} 个，合计 {:.1f} MB，约占单仓 1G 附件上限的 {:.0f}%）：".format(
            len(planned), total / 1048576, total / max(args.max_bytes, 1) * 100))
        for asset in planned:
            log("  - {}（{:.1f} MB）".format(asset["name"], _attachment_size(asset) / 1048576))
        if has_gitee:
            prune(
                args.keep,
                0,
                planned_sizes,
                args.max_bytes,
                enforce_keep=True,
                dry_run=True,
                current_tag=tag,
            )
        return 0

    gitee_release = ensure_release(tag, name, body, bool(release.get("prerelease")), commit)
    assets = collect_assets(args.assets_dir, release, dry_run=False)
    target_sizes = {path.name: path.stat().st_size for path in assets}
    # 上传前先按预算腾空间，避免旧版本占满 1G 配额后新包传一半失败。
    prune(
        args.keep,
        gitee_release["id"],
        target_sizes,
        args.max_bytes,
        enforce_keep=False,
        dry_run=False,
        current_tag=tag,
    )
    log("开始上传 {} 个附件".format(len(assets)))
    uploaded = sync_assets(gitee_release["id"], assets, dry_run=False)
    verify_assets(gitee_release["id"], assets)
    prune(
        args.keep,
        gitee_release["id"],
        target_sizes,
        args.max_bytes,
        enforce_keep=True,
        dry_run=False,
        current_tag=tag,
    )

    log("完成：{} 个附件新上传，发行版 https://gitee.com/{}/{}/releases/tag/{}".format(
        uploaded, GITEE_OWNER, GITEE_REPO, tag))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
    except (ApiError, RuntimeError) as exc:
        # CI 里给出一条可读的失败原因，而不是一屏 traceback。
        print("错误：" + str(exc), file=sys.stderr)
        sys.exit(1)
