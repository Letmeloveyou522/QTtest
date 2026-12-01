"""QtTest 결과(txt)를 읽어서 평가 항목별 체크리스트(마크다운)로 바꿔 출력한다.

테스트 함수 이름의 앞부분(create_, update_ ...)으로 평가 항목을 구분한다.
다른 프로젝트에도 같은 이름 규칙으로 테스트를 쓰면 그대로 재사용할 수 있다.
"""

import re
import sys
from collections import OrderedDict

CATEGORIES = OrderedDict([
    ("create_", "데이터 입력 (계좌 개설)"),
    ("update_", "데이터 수정"),
    ("delete_", "데이터 삭제 (계좌 해지)"),
    ("search_", "데이터 검색"),
    ("deposit_", "입금 / 잔고"),
    ("withdraw_", "출금"),
    ("transfer_", "송금"),
    ("security_", "보안 (PIN 해시, 잠금)"),
])

LINE = re.compile(r"^(PASS|FAIL!|SKIP|XFAIL|XPASS)\s*:\s*\w+::(\w+)\((.*)\)")


def main(path: str) -> None:
    try:
        with open(path, encoding="utf-8") as f:
            lines = f.readlines()
    except FileNotFoundError:
        print("## 기능 체크리스트\n\n테스트 결과 파일이 없습니다. 빌드 단계에서 실패했는지 확인하세요.")
        return

    stats = OrderedDict((prefix, {"pass": 0, "fail": 0, "failed": []}) for prefix in CATEGORIES)
    total_pass = total_fail = 0

    for line in lines:
        m = LINE.match(line.strip())
        if not m:
            continue
        status, func, tag = m.groups()
        prefix = next((p for p in CATEGORIES if func.startswith(p)), None)
        ok = status in ("PASS", "XFAIL", "SKIP")
        total_pass += ok
        total_fail += not ok
        if prefix is None:
            continue
        if ok:
            stats[prefix]["pass"] += 1
        else:
            stats[prefix]["fail"] += 1
            stats[prefix]["failed"].append(f"{func}({tag})")

    print("## 기능 체크리스트\n")
    print("| 평가 항목 | 결과 | 통과 / 전체 |")
    print("| --- | --- | --- |")
    for prefix, label in CATEGORIES.items():
        s = stats[prefix]
        n = s["pass"] + s["fail"]
        if n == 0:
            mark = "⚠️ 테스트 없음"
        elif s["fail"] == 0:
            mark = "✅"
        else:
            mark = "❌"
        print(f"| {label} | {mark} | {s['pass']} / {n} |")

    print(f"\n전체 테스트: 통과 {total_pass}, 실패 {total_fail}\n")
    failed = [f for s in stats.values() for f in s["failed"]]
    if failed:
        print("### 실패한 테스트\n")
        for f in failed:
            print(f"- `{f}`")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "test-results.txt")
