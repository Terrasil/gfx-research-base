#include <gfx/research/gpu_timer.hpp>

#include <glad/gl.h>

namespace gfx::research {
    GpuTimer::GpuTimer() = default;
    GpuTimer::~GpuTimer() {
        if (queries_[0]) glDeleteQueries(static_cast<GLsizei>(queries_.size()), queries_.data());
    }

    void GpuTimer::ensure_created() {
        if (!queries_[0]) glGenQueries(static_cast<GLsizei>(queries_.size()), queries_.data());
    }

    bool GpuTimer::try_resolve_oldest() {
        if (!pending_) return false;
        // A generated name alone is not a submitted GL_TIMESTAMP query.
        const std::size_t oldest = (slot_ + slot_count - pending_) % slot_count;
        const auto first = queries_[oldest * 2];
        const auto last = queries_[oldest * 2 + 1];
        GLint available = GL_FALSE;
        glGetQueryObjectiv(last, GL_QUERY_RESULT_AVAILABLE, &available);
        if (!available) return false;

        GLuint64 start_time = 0, end_time = 0;
        glGetQueryObjectui64v(first, GL_QUERY_RESULT, &start_time);
        glGetQueryObjectui64v(last, GL_QUERY_RESULT, &end_time);
        --pending_;
        if (end_time >= start_time) {
            last_milliseconds_ = static_cast<double>(end_time - start_time) / 1'000'000.0;
            has_result_ = true;
        }
        return true;
    }

    void GpuTimer::begin() {
        if (active_) return;
        ensure_created();
        // Keep the CPU nonblocking. If the GPU is still using all four slots,
        // skip this measurement and retry at the next begin().
        if (pending_ == slot_count && !try_resolve_oldest()) return;
        active_ = true;
        glQueryCounter(queries_[slot_ * 2], GL_TIMESTAMP);
    }

    void GpuTimer::end() {
        if (!active_) return;
        glQueryCounter(queries_[slot_ * 2 + 1], GL_TIMESTAMP);
        active_ = false;
        slot_ = (slot_ + 1) % slot_count;
        ++pending_;
        if (pending_ == slot_count) try_resolve_oldest();
    }
}
