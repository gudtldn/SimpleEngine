#include "SimpleEngine/Core/Subsystem/SubsystemCollection.h"

#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Utility/Debug.h"

#include <algorithm>
#include <utility>


namespace se
{
SubsystemCollection::~SubsystemCollection()
{
    Release();
}

bool SubsystemCollection::Initialize(Application& application)
{
    bool has_missing = false;
    for (const Entry& entry : entries)
    {
        for (const SubsystemDependency& dependency : entry.desc->dependencies)
        {
            if (!FindEntry(dependency.id))
            {
                ConsoleLog(ELogLevel::Error, "SubsystemCollection: {} requires {}, but it is not added", entry.desc->name, dependency.name);
                has_missing = true;
            }
        }
    }

    if (has_missing || !SortByDependencies())
    {
        return false;
    }

    for (Entry& entry : entries)
    {
        std::unique_ptr<SubsystemBase> subsystem = entry.desc->create();
        subsystem->application = &application;

        for (const SubsystemDependency& dependency : entry.desc->dependencies)
        {
            // 정렬되어 있으므로 의존 대상은 이미 초기화되어 있음을 보장
            subsystem->dependencies.Push(FindEntry(dependency.id)->instance.get());
        }

        if (!subsystem->Initialize())
        {
            ConsoleLog(ELogLevel::Error, "SubsystemCollection: {} failed to initialize", entry.desc->name);

            // 실패한 Subsystem은 Release 없이, 의존 대상보다 먼저 소멸
            subsystem.reset();
            Release();
            return false;
        }
        entry.instance = std::move(subsystem);
        ConsoleLog(ELogLevel::Debug, "SubsystemCollection: {} initialized", entry.desc->name);
    }
    return true;
}

void SubsystemCollection::Release()
{
    for (usize i = entries.Len(); i > 0; --i)
    {
        if (std::unique_ptr<SubsystemBase>& instance = entries[i - 1].instance)
        {
            instance->Release();
            instance.reset();
        }
    }
}

void SubsystemCollection::Add(const SubsystemDesc& desc)
{
    SE_ASSERT(!FindEntry(desc.id), "SubsystemCollection: {} is already added", desc.name);
    entries.Push({ .id = desc.id, .desc = &desc, .instance = nullptr });
}

void SubsystemCollection::RegisterFrameSchedule(FrameScheduler& scheduler)
{
    for (const Entry& entry : entries)
    {
        if (entry.instance)
        {
            entry.instance->RegisterFrameSchedule(scheduler);
        }
    }
}

Optional<const SubsystemCollection::Entry&> SubsystemCollection::FindEntry(TypeId id) const
{
    return entries.FindBy([id](const Entry& entry) { return entry.id == id; });
}

bool SubsystemCollection::SortByDependencies()
{
    // 실행할 때마다 순서가 같도록 이름순으로 정렬
    std::ranges::sort(entries, {}, [](const Entry& entry) { return entry.desc->name; });

    // entries 앞에서부터 초기화 순서가 정해진 Subsystem의 수
    usize placed_count = 0;

    // 필요한 Subsystem이 이미 정렬되어있는지 검사
    const auto is_placed = [&](const SubsystemDependency& dependency) -> bool
    {
        return std::ranges::contains(entries.begin(), entries.begin() + placed_count, dependency.id, &Entry::id);
    };

    // Subsystem을 지금 초기화해도 되는지 검사
    const auto is_ready = [&](const Entry& entry) -> bool
    {
        return std::ranges::all_of(entry.desc->dependencies, is_placed);
    };

    for (; placed_count < entries.Len(); ++placed_count)
    {
        // 다음으로 초기화할 Subsystem을 찾음
        Entry* ready = std::ranges::find_if(entries.begin() + placed_count, entries.end(), is_ready);
        if (ready == entries.end())
        {
            LogCycle(placed_count);
            return false;
        }

        // 찾은 Subsystem을 rotate를 사용해서 다음 초기화 순서로 옮김 (swap은 나머지 서브시스템의 이름순을 깨뜨림)
        std::ranges::rotate(entries.begin() + placed_count, ready, ready + 1);
    }
    return true;
}

void SubsystemCollection::LogCycle(usize placed_count) const
{
    // 아직 정렬하지 못한 의존 대상인지 검사
    const auto is_remaining = [&](const SubsystemDependency& dependency) -> bool
    {
        return !std::ranges::contains(entries.begin(), entries.begin() + placed_count, dependency.id, &Entry::id);
    };

    // 순환을 찾기 위해, 정렬하지 못한 의존 대상을 따라가며 지나온 Subsystem을 path에 기록
    // path에 이미 있는 Subsystem이 다시 나오면 멈춤
    Array<const Entry*> path;
    const Entry* current = &entries[placed_count];
    while (!path.Contains(current))
    {
        path.Push(current);
        const SubsystemDependency* dependency = std::ranges::find_if(current->desc->dependencies, is_remaining);
        current = &*FindEntry(dependency->id);
    }

    // path의 앞부분은 순환에 속하지 않을 수 있으므로, 다시 나온 Subsystem부터 출력
    String cycle;
    for (usize i = *path.Find(current); i < path.Len(); ++i)
    {
        cycle += String::Format("{} -> ", path[i]->desc->name);
    }
    cycle += current->desc->name;

    ConsoleLog(ELogLevel::Error, "SubsystemCollection: circular dependency: {}", cycle);
}
} // namespace se
