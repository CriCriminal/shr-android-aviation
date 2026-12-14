#pragma once
#include <roads/road.h>
#include <roads/roadsegment.h>
#include <roads/roadmanager.h>
#include <render/IntersectManager/IntersectManager.h>
#include <algorithm>
#include <cmath>

namespace aviation {
// A virtual road position for exterior streaming only. Never move the vehicle.
class StreamingRoute {
    rmt::Vector points[256];
    rmt::Vector current, lastQuery;
    unsigned next = 0, count = 0;
    bool initialized = false;

    static RoadSegment* Nearest(const rmt::Vector& pos)
    {
        RoadSegment* segment = nullptr;
        float distance = 0.f;
        GetIntersectManager()->FindClosestRoad(pos, 160.f, segment, distance);
        return segment;
    }

    void Plan(const rmt::Vector& pos)
    {
        auto* target = Nearest(pos);
        if (!target) return;
        auto* manager = RoadManager::GetInstance();
        const float finish = manager->DetermineSegmentT(pos, target);
        rmt::Vector end;
        target->GetPosition(finish, .5f, &end);
        if (!initialized) {
            current = end;
            initialized = true;
            return;
        }
        auto* source = Nearest(current);
        if (!source) return;
        next = count = 0;
        if (source != target) {
            RoadManager::PathElement a{RoadManager::ET_NORMALROAD, source->GetRoad()};
            RoadManager::PathElement b{RoadManager::ET_NORMALROAD, target->GetRoad()};
            const float from = manager->DetermineRoadT(source, manager->DetermineSegmentT(current, source));
            const float to = manager->DetermineRoadT(target, finish);
            SwapArray<RoadManager::PathElement> path;
            path.Allocate(manager->GetMaxPathElements());
            manager->FindPathElementsBetween(false, a, std::clamp(from, 0.f, 1.f), current,
                                              b, std::clamp(to, 0.f, 1.f), end, path);
            for (int i = 0; i < path.mUseSize; ++i) {
                if (path[i].type != RoadManager::ET_NORMALROAD) continue;
                auto* road = static_cast<Road*>(path[i].elem);
                const int last = int(road->GetNumRoadSegments()) - 1;
                if (last < 0) continue;
                const bool reverse = i > 0 ? path[i-1].elem == road->GetDestinationIntersection() :
                    (i+1 < path.mUseSize ? path[i+1].elem == road->GetSourceIntersection() : from > to);
                const int firstIndex = road == source->GetRoad() ? int(source->GetSegmentIndex()) : (reverse ? last : 0);
                const int endIndex = road == target->GetRoad() ? int(target->GetSegmentIndex()) : (reverse ? 0 : last);
                for (int j = firstIndex; j >= 0 && j <= last; j += reverse ? -1 : 1) {
                    if (count >= 254) { lastQuery = current; return; }
                    auto* segment = road->GetRoadSegment(j);
                    if (j == firstIndex && road != source->GetRoad())
                        segment->GetPosition(reverse ? 1.f : 0.f, .5f, &points[count++]);
                    if (segment == target) break;
                    segment->GetPosition(reverse ? 0.f : 1.f, .5f, &points[count++]);
                    if (j == endIndex) break;
                }
            }
        }
        points[count++] = end;
    }

public:
    void Reset() { initialized = false; count = next = 0; }

    bool Advance(const rmt::Vector& position, rmt::Vector& result)
    {
        if (next == count && (!initialized || (position - lastQuery).MagnitudeSqr() >= 16.f)) {
            lastQuery = position;
            Plan(position);
        }
        if (!initialized) return false;
        // Short steps keep thin load volumes active in traversal order.
        float budget = 1.5f;
        while (next < count) {
            rmt::Vector delta = points[next] - current;
            const float length = delta.Magnitude();
            if (length > budget) {
                delta.Scale(budget / length);
                current += delta;
                break;
            }
            current = points[next++];
            budget -= length;
        }
        result = current;
        return true;
    }
};
}
