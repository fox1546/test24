#pragma once
#include <string>
#include <vector>
#include <algorithm>

struct VideoSegment {
    std::wstring filePath;
    double startTime;
    double endTime;
    double duration;
    
    VideoSegment() : startTime(0), endTime(0), duration(0) {}
    VideoSegment(const std::wstring& path, double start, double end)
        : filePath(path), startTime(start), endTime(end), duration(end - start) {}
};

class Timeline {
private:
    std::vector<VideoSegment> m_segments;
    double m_totalDuration;
    
public:
    Timeline() : m_totalDuration(0) {}
    
    size_t GetSegmentCount() const { return m_segments.size(); }
    double GetTotalDuration() const { return m_totalDuration; }
    
    const VideoSegment& GetSegment(size_t index) const {
        return m_segments[index];
    }
    
    VideoSegment& GetSegment(size_t index) {
        return m_segments[index];
    }
    
    void AddSegment(const VideoSegment& segment) {
        m_segments.push_back(segment);
        m_totalDuration += segment.duration;
    }
    
    void RemoveSegment(size_t index) {
        if (index < m_segments.size()) {
            m_totalDuration -= m_segments[index].duration;
            m_segments.erase(m_segments.begin() + index);
        }
    }
    
    void MoveSegmentUp(size_t index) {
        if (index > 0 && index < m_segments.size()) {
            std::swap(m_segments[index], m_segments[index - 1]);
        }
    }
    
    void MoveSegmentDown(size_t index) {
        if (index < m_segments.size() - 1) {
            std::swap(m_segments[index], m_segments[index + 1]);
        }
    }
    
    void Clear() {
        m_segments.clear();
        m_totalDuration = 0;
    }
    
    void UpdateSegmentDuration(size_t index, double newDuration) {
        if (index < m_segments.size()) {
            double oldDuration = m_segments[index].duration;
            m_segments[index].duration = newDuration;
            m_totalDuration += (newDuration - oldDuration);
        }
    }
    
    std::vector<VideoSegment>::iterator begin() { return m_segments.begin(); }
    std::vector<VideoSegment>::iterator end() { return m_segments.end(); }
    std::vector<VideoSegment>::const_iterator begin() const { return m_segments.begin(); }
    std::vector<VideoSegment>::const_iterator end() const { return m_segments.end(); }
};
