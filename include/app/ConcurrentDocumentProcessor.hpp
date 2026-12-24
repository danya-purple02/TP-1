#pragma once

#include "app/DocumentClient.hpp"
#include "app/RuntimeLibrary.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace ConcurrentDocumentProcessor
{
struct DocumentResult
{
    std::vector<MarkdownElement> elements;
    std::exception_ptr error;
};

[[nodiscard]] inline std::size_t workerCount(std::size_t documentCount) noexcept
{
    const auto hardware = std::max(1U, std::thread::hardware_concurrency());
    return std::min({documentCount, static_cast<std::size_t>(hardware), std::size_t{16}});
}

[[nodiscard]] inline std::vector<DocumentResult> process(
    const std::vector<std::filesystem::path>& documents, const RuntimeLibrary& parser)
{
    // Allocate all result slots before starting any worker.
    std::vector<DocumentResult> results(documents.size());
    std::atomic_size_t nextIndex{0};

    auto worker = [&]() noexcept
    {
        for (;;)
        {
            // Each index is assigned to exactly one worker.
            const auto index = nextIndex.fetch_add(1, std::memory_order_relaxed);
            if (index >= documents.size())
            {
                return;
            }

            auto& result = results[index];
            try
            {
                // Pass UTF-8 bytes through the load-time DLL interface.
                const auto utf8Path = documents[index].u8string();
                const std::string filePath(utf8Path.begin(), utf8Path.end());
                const DocumentClient document(filePath.c_str());
                result.elements = parser.parse(document.getLines());
            }
            catch (...)
            {
                result.error = std::current_exception();
            }
        }
    };

    // Workers are destroyed before the captured objects, even on exceptions.
    std::vector<std::jthread> workers;
    const auto count = workerCount(documents.size());
    workers.reserve(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        workers.emplace_back(worker);
    }

    // Join explicitly before accessing or moving the result vector.
    for (auto& thread : workers)
    {
        thread.join();
    }

    return results;
}
} // namespace ConcurrentDocumentProcessor
