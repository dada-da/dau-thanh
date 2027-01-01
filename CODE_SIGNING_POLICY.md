# Code signing policy

**Status:** Dấu Thanh is preparing an application to SignPath Foundation.
Current releases are **not signed**. This page will be updated if the
application is accepted.

Once accepted: free code signing provided by
[SignPath.io](https://about.signpath.io), certificate by
[SignPath Foundation](https://signpath.org).

## Team roles

| Role | Member |
| --- | --- |
| Committers and reviewers | Cao Duc Anh ([@dada-da](https://github.com/dada-da)) |
| Approvers | Cao Duc Anh ([@dada-da](https://github.com/dada-da)) |

- Changes from anyone else need a pull request, reviewed by a reviewer.
- Every signing request needs manual approval by an approver.
- Every team member must use multi-factor authentication on GitHub and
  SignPath.

## What gets signed

Only the Windows executables of Dấu Thanh, built from this repository by the
[release workflow](.github/workflows/release.yml) on GitHub Actions when a
version tag is pushed. Files built on a personal computer are never signed.
Official downloads are only on the
[Releases page](https://github.com/dada-da/dau-thanh/releases).

## Privacy policy

Dấu Thanh is an input method, so it has to process the keys you press.

- It never connects to the network, and has no telemetry and no automatic
  updates.
- It does not log or save what you type. The word being typed is kept in
  memory only.
- It saves only your settings and your own macro table, as files on your
  computer.

## Changes to your system

Dấu Thanh has no installer and needs no administrator rights. It starts with
Windows only if you turn that on. It then adds one value named `DauThanh` to
`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`.

To uninstall:

1. Turn off "Khởi động cùng Windows" under "Nâng cao".
2. Click "Kết thúc".
3. Delete the executable, `DauThanh.ini` and `DauThanh-macro.txt`. If they are
   not next to the executable, delete the folder `%APPDATA%\DauThanh`.

## Reporting a problem

If a file claims to be Dấu Thanh but did not come from the Releases page, or
a release does something not described here, open an
[issue](https://github.com/dada-da/dau-thanh/issues).

---

## Tóm tắt tiếng Việt

- Các bản hiện tại **chưa có chữ ký số**. Dự án đang chuẩn bị nộp đơn cho
  SignPath Foundation, nơi ký số miễn phí cho phần mềm mã nguồn mở.
- Chỉ ký file do GitHub Actions build từ mã nguồn này. Mỗi lần ký đều phải có
  Cao Duc Anh duyệt.
- Dấu Thanh không kết nối mạng, không ghi lại nội dung bạn gõ. Chỉ lưu cài đặt
  và bảng gõ tắt trên máy bạn.
- Chỉ tự mở cùng Windows khi bạn bật tuỳ chọn đó.
