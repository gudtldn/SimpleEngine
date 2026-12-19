---
작성일: 2026-10-13
최종 수정일: 2026-11-04
작성 완료: false
tags:
  - foundation
  - reflection
---
# 레거시 리플렉션 시스템을 갈아엎은 이유

> **한 줄 요약**: 기존 레거시 리플렉션 시스템은 직렬화 시스템과 깊게 얽혀있었고, 이로 인해 확장시 여러 구조적 문제가 발생했다.


## 1. 기존 레거시 리플렉션 시스템의 문제점

기존 레거시 시스템은 아래와 같은 아키텍처적, 구조적 문제가 있었다.

1. **코어가 소비자(에디터, 직렬화, ECS)의 내용을 알고 있음.** <- 이게 모든 문제의 시작.
2. 코어에서 Enum Tag를 정의하지만, 정작 `RegistrationTrait<T>`의 특수화 부분은 다른 파일에 있어, 자칫 include를 누락하면 IFNDR로 인한 UB가 발생하기 쉬운 구조였음.
3. `TypeInfo`가 TypeKind(Enum)와 각 Kind에 해당하는 함수 포인터나 데이터를 모두 가지고 있어, `kind=Enum`인데, `enum_entries=null` 같은 모순 상태를 표현 가능함.
4. 레거시 `TypeId`는 `__FUNCSIG__`에서 추출한 이름(`"class se::Foo"`)을 그대로 사용하여 바이너리 캐시에 저장되는데, 컴파일러가 바뀌면 데이터가 무효화됨.
5. Annotation이 .h/.cpp 양쪽에서 관리되어, 둘중 어떤게 진짜인지 햇갈림.

## 2. 어떤 구조로 재설계 했는가?

이번 리플렉션 설계에 앞서서, 다음과 같은 내용을 적극 참고했다.
- `bevy_reflect`: 서술(타입 정보)과 능력(타입으로 할 수 있는 일)을 나누는 계층 구조, 필드는 기본적으로 전부 등록하고 제외할 것만 표시(opt-out)
- C++26 리플렉션: 어노테이션을 필드 앞에 두는 방식, 서술을 함수 포인터 없는 순수 데이터로 (나중에 그대로 옮기려고)

이번에 설계한 새로운 구조는, 아래와 같이 확실하게 계층 구조를 분리하여 설계했다.

| 계층     | 무엇                                              | 담는 것                                    |
| ------ | ----------------------------------------------- | --------------------------------------- |
| 1. 서술  | `TypeInfo` (`TypeRegistry`)                     | 이름, 크기, 필드, 부모, 어노테이션. 함수 포인터 없는 순수 데이터 |
| 2. 접근  | `ValueOps`, `TypeRecord` (각자 레지스트리)             | 생성/소멸/컨테이너 조작, 캐스트용 부모 테이블              |
| 3. 소비자 | `SerializePlanRegistry`, `ECSRegistry`, 에디터 드로어 | 각 소비자가 상위 계층을 읽고 자기 방식으로 해석             |

- 1층과 2층을 나눈 이유: 서술은 C++26에서 컴파일 타임에 만들 수 있지만, 연산은 C++26에서도 런타임 함수 포인터라서.
- 2층과 3층을 나눈 이유: 2층은 모든 타입이 똑같이 가지는 닫힌 집합, 3층은 누가 무엇을 붙일지 모르는 열린 집합이라서.

## 3. 어떻게 동작하는가?

아래와 같은 구조체가 있을 때
```cpp
// Foo.h
struct Foo : Base
{
    i32 hp;

    SE_ANNOTATE(cache, se::Ignore)
    Cache* cache;
};
SE_DECLARE_REFLECTION(se::Foo, SE_CORE_API)

// Foo.cpp
SE_REFLECT_BEGIN(se::Foo, se::ecs::Component)
    SE_BASE(se::Base)
    SE_FIELD(hp)
    SE_FIELD(cache)
SE_REFLECT_END()
```

다음과 같이 등록과 AnnotationHook 호출이 진행된다.
```mermaid
sequenceDiagram
    participant DLL as DLL 로드 (정적 초기화)
    participant E as EnsureRegistered<Foo>
    participant TR as TypeRegistry
    participant F as Registrar<Foo>::Fill
    participant H as RegistrationTraits<ecs::Component>
    DLL->>E: SE_REFLECT_BEGIN의 정적 변수
    E->>E: 캐시 확인, 락
    E->>TR: 슬롯 만들기 (이름, 크기, 정렬)
    E->>F: 필드·부모 기록
    F->>E: EnsureRegistered<i32>, <Base> (재귀)
    E->>TR: ValueOps, TypeRecord 설치
    E->>E: 캐시 게시, 락 해제
    DLL->>H: OnTypeRegistered<Foo>(annotation)
    H->>H: ECSRegistry에 ComponentOps<Foo> 등록
```
