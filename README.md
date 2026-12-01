# 간편 계좌 관리 (Qt Simple Bank)

Qt 6 Widgets와 SQLite로 만든 계좌 관리 프로그램입니다. 계좌 개설·수정·해지·검색과 입금·출금·송금·거래 내역 조회를 지원합니다.

![실행 화면](docs/screenshot.png)

- **웹에서 바로 실행**: `https://<깃허브아이디>.github.io/<레포이름>/` (데모 PIN `2580`)
- **Windows 실행 파일**: Actions 탭 → 최근 "Build & Test" 실행 → 하단 Artifacts의 `QtSimpleBank-windows` 다운로드

---

## 1. 기획서

### 목적
은행 창구 직원이 고객 계좌를 관리하는 상황을 가정한 데스크톱 프로그램입니다. 실습 평가 필수 기능인 **데이터 입력·수정·삭제·검색**을 계좌 관리에, 부가 기능을 **입출금·송금**에 적용했습니다.

### 기능 목록

| 구분 | 기능 | 설명 |
| --- | --- | --- |
| 입력 | 계좌 개설 | 예금주, 연락처, PIN(4자리), 첫 입금액 입력. 계좌번호 자동 생성 |
| 수정 | 고객 정보 수정, PIN 변경 | 이름·연락처 수정. PIN은 현재 PIN 확인 후 변경 |
| 삭제 | 계좌 해지 | PIN 확인 필요, 잔액이 0원일 때만 가능, 거래 내역도 함께 삭제 |
| 검색 | 통합 검색 | 이름·계좌번호·연락처 일부로 검색 |
| 거래 | 입금 / 출금 / 송금 | 출금·송금은 PIN 필요. 1회 한도 1,000만 원 |
| 조회 | 잔고, 거래 내역 | 거래 후 잔액, 상대 계좌, 메모를 최신순으로 표시 |
| 관리 | 잠금 해제 | PIN 5회 오류로 잠긴 계좌를 관리자가 해제 |

### 화면 구성
- **상단**: 검색창, 전체 보기, 새 계좌 개설
- **왼쪽**: 계좌 목록 (계좌번호, 예금주, 연락처, 잔액, 상태)
- **오른쪽**: 선택한 계좌의 정보 / 거래 입력 / 거래 내역

### 보안 설계
| 위협 | 대응 |
| --- | --- |
| DB 유출 시 PIN 노출 | PIN을 평문으로 저장하지 않고 **PBKDF2-HMAC-SHA256 + 계좌별 랜덤 salt**로 해시 |
| PIN 무작위 대입 | **5회 연속 실패 시 계좌 잠금**, 관리자만 해제 가능 |
| 추측하기 쉬운 PIN | `1111`, `1234`, `4321` 같은 반복·연속 숫자 거부 |
| SQL 인젝션 | 모든 쿼리를 `prepare` + `bindValue`로 실행. LIKE 검색의 `%`, `_`도 이스케이프 |
| 송금 중 오류로 돈이 사라짐 | 출금과 입금을 **하나의 트랜잭션**으로 묶어 하나라도 실패하면 둘 다 취소 |
| 잘못된 입력 | 이름(한글·영문), 연락처(010-xxxx-xxxx), 금액 범위를 서비스 계층에서 검증 |
| 금액 계산 오차 | 금액을 실수(double)가 아닌 정수(원 단위 `qint64`)로 저장 |

### 평가 기준 대응

| 평가 항목 | 배점 | 이 프로젝트에서 |
| --- | --- | --- |
| UI | 20 | 목록·상세·거래를 한 화면에 배치, 입금(초록)/출금(빨강) 색 구분, 입력 즉시 검증 메시지 |
| 기능 구현 | 30 | 입력·수정·삭제·검색 + 입금·출금·송금·거래 내역·잠금 |
| 코드 | 30 | UI와 로직 분리(`BankService`), 저장소 인터페이스, 단위 테스트 44개, CI 자동 검증 |
| 외부 리소스 활용 | 10 | SQLite(Qt SQL), Qt Network의 PBKDF2, GitHub Actions, WebAssembly 배포 |
| 문서 | 10 | 이 README |

---

## 2. 구조

```
src/
├── main.cpp                  # 저장소 선택(SQLite/메모리) 후 메인 창 실행
├── core/                     # UI와 무관한 핵심 로직 (테스트 대상)
│   ├── Models.h              # Account, Transaction 구조체
│   ├── AccountStore.h        # 저장소 인터페이스
│   ├── SqliteAccountStore.*  # SQLite 구현
│   ├── MemoryAccountStore.*  # 메모리 구현 (테스트, SQLite 없는 환경)
│   ├── PinHasher.*           # PIN 해시
│   └── BankService.*         # 검증·거래 규칙 (UI는 이 클래스만 호출)
└── ui/
    ├── MainWindow.*          # 메인 화면
    ├── AccountDialog.*       # 계좌 개설 / 정보 수정
    └── PinDialog.*           # PIN 확인 / 변경
tests/
└── tst_bankservice.cpp       # QtTest 단위 테스트
.github/
├── workflows/ci.yml          # 빌드 + 테스트 + Windows 패키징
├── workflows/pages.yml       # WebAssembly 빌드 → GitHub Pages
└── scripts/test_summary.py   # 테스트 결과 → 기능 체크리스트
```

**UI와 로직을 나눈 이유**: 입력 검증과 거래 규칙이 전부 `BankService`에 있어서, 화면 없이도 테스트할 수 있고 UI를 바꿔도 규칙은 그대로 유지됩니다.

---

## 3. 실행 방법

### Qt Creator
1. `File → Open File or Project` → `CMakeLists.txt` 선택
2. Kit: **Desktop Qt 6.12.1 MinGW 64-bit** → Configure Project
3. ▶ 실행

데이터는 `%APPDATA%\QtSimpleBank\QtSimpleBank\bank.db`에 저장됩니다. 샘플 데이터로 시작하려면 `Projects → Run → Command line arguments`에 `--demo`를 넣으세요. (PIN `2580`, 종료하면 사라짐)

### 테스트
Qt Creator 하단 `Tests` 패널, 또는 빌드 폴더에서 `ctest --output-on-failure`

---

## 4. 자동 검증 (GitHub Actions)

푸시하면 두 워크플로가 자동으로 돕니다.

| 워크플로 | 하는 일 | 결과 확인 |
| --- | --- | --- |
| **Build & Test** | Linux·Windows에서 빌드, 테스트 44개 실행, Windows 실행 파일 zip 생성 | 커밋 옆 ✅/❌, 실행 화면 Summary의 **기능 체크리스트** |
| **Web Demo** | WebAssembly로 빌드해서 GitHub Pages에 배포 | `https://<아이디>.github.io/<레포>/` |

**처음 한 번만 설정**: 레포 `Settings → Pages → Build and deployment → Source`를 **GitHub Actions**로 변경

**다른 프로젝트 검사에 재사용하기**: 테스트 함수 이름을 `create_`, `update_`, `delete_`, `search_`로 시작하게 쓰고 `.github` 폴더를 복사하면, 같은 체크리스트가 Summary에 나옵니다.

### 웹 버전 제한
- 새로고침하면 데이터가 처음 상태로 돌아갑니다. (브라우저 메모리에만 저장)
- 첫 로딩에 몇 초 걸릴 수 있습니다. (한글 폰트 포함)

---

## 라이선스 참고
- 웹 버전에 포함된 한글 폰트: [나눔고딕](https://github.com/google/fonts/tree/main/ofl/nanumgothic) (SIL Open Font License 1.1, `resources/fonts/OFL.txt`)
