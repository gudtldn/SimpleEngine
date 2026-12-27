#pragma once

#include "SimpleEngine/Core/Container/FixedArray.h"
#include "SimpleEngine/Core/Reflection/TypeId.h"
#include "SimpleEngine/Core/Reflection/TypeShape.h"

#include <tuple>


namespace se::detail
{
/** static 수명의 어노테이션 값 튜플(&values)을 받아, 각 원소의 주소를 담은 AnnotationRef 배열로 바꿉니다. */
template <typename Tuple>
consteval auto MakeRefs(const Tuple* values)
{
    return std::apply([]<typename... Annotations>(const Annotations&... annotations)
    {
        return FixedArray<AnnotationRef, sizeof...(Annotations)>{
            AnnotationRef{
                .type = TypeId::Of<Annotations>(),
                .value = &annotations,
            }...
        };
    }, *values);
}
} // namespace se::detail
