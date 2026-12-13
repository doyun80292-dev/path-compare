# Changelog

형식은 [Keep a Changelog](https://keepachangelog.com/ko/1.1.0/)를 따른다.

## [1.0.1] - 2026-12-13 (제출 직전 점검)

### Changed

- `Dockerfile`에 valgrind 추가 (`make cache`가 컨테이너 안에서 바로 돌게)
- 템플릿(`algorithm-env`)의 `.vscode/` 설정 복원 — README · devcontainer가 가리키던 파일. 이 저장소에 맞지 않는 주석과 `src/main.py` 디버그 구성만 정리
- 최종 보고서 디자인 정리(음영 없는 미니멀 디자인), 3.4절 코드 작성 주체 문구와 9.3절 AI 사용 내역 보완. 실험 · 측정값은 그대로

## [1.0] - 2026-12 (최종 제출)

### Added

- 계측: 꺼낸 횟수(`pops`), 힙 이동 횟수(`heapSteps`) — `results.csv`에 열 추가
- 가중 A* 몸통 `bestFirstSearchWeighted` (f = den·g + num·맨해튼), `--weights`
- 씨앗 10개 반복 `--seeds` → `seeds.csv`, `seeds-summary.csv`
- 힙 크기 실험: `--heapbench`(힙 단독), `--padding`(Dijkstra 힙에 안 꺼내지는 값 덧넣기)
- `--open K N`(확장 절반 시점 open 칸 그림), `--one`(단일 실행 + 확장 순서 지역성), `make cache`(`tools/cache.sh`, cachegrind)
- 유닛 테스트 5개 (가중 A* 상한 · w = 1 동치 · 덧넣기 무영향 · 계측 관계) → 45개
- 실행 화면 캡처 `report/screens/`, 최종 보고서 `report/final-report.html` · `.pdf`

### Changed

- `bestFirstSearch(hUnit)`는 `bestFirstSearchWeighted(hUnit, 1)`을 부른다 (결과 · 횟수 동일, 테스트로 확인)
- `make charts`가 최종 실험 CSV · 그림도 함께 만든다

## [0.1] - 2026-10-18 (중간 제출)

### Added

- 공통 인터페이스 `PathAlgorithm`과 방식 표 — BFS · Dijkstra · A*
- 측정: 확장 칸 · 힙/큐 삽입 · open 최대 · 추가 메모리 · 경로 비용, 경로 검증(`pathValid`)
- 지도 5종(빈 지도 · 무작위 벽 · 미로 · 지형 비용 · 도로망), minstd 씨앗 고정
- 실험: 지도별(n = 513), n 배가(65 ~ 2,049), 확장 칸 그림(`--visit`), 지도 출력(`--map`)
- 유닛 테스트 40개 (Bellman-Ford 식 정답 계산기와 교차 검증), `make asan`
- 그래프 도구(`tools/`), 중간 발표 슬라이드(`slides/midterm.pdf`)

### Removed

- 템플릿의 예제(버블 정렬)와 Python 구현
