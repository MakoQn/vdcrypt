#pragma once

#include <signal.h>

namespace vdcrypt::infrastructure
{

/**
 * @brief Управляет обработкой сигнала прерывания операции в приложении.
 */
class SignalHandler final
{
  public:
    /**
     * @brief Устанавливает обработчик сигнала SIGINT и сохраняет прежнюю обработку.
     * @throws domain::OperationException Если установить обработчик не удалось.
     */
    SignalHandler();

    /**
     * @brief Восстанавливает прежний обработчик сигнала SIGINT.
     */
    ~SignalHandler() noexcept;

    /**
     * @brief Запрещает копирование объекта управления сигналами.
     * @param other Исходный объект.
     */
    SignalHandler(const SignalHandler &other) = delete;

    /**
     * @brief Запрещает копирующее присваивание объекта управления сигналами.
     * @param other Исходный объект.
     */
    SignalHandler &operator=(const SignalHandler &other) = delete;

    /**
     * @brief Запрещает перемещение объекта управления сигналами.
     * @param other Исходный объект.
     */
    SignalHandler(SignalHandler &&other) = delete;

    /**
     * @brief Запрещает перемещающее присваивание объекта управления сигналами.
     * @param other Исходный объект.
     */
    SignalHandler &operator=(SignalHandler &&other) = delete;

    /**
     * @brief Проверяет получение сигнала прерывания операции.
     * @return Истина, если получен сигнал SIGINT.
     */
    [[nodiscard]] static bool is_interrupted() noexcept;

    /**
     * @brief Прерывает выполнение операции в безопасной точке прикладного сценария.
     * @throws domain::OperationException Если получен сигнал SIGINT.
     */
    static void throw_if_interrupted();

    /**
     * @brief Повторно отправляет сигнал SIGINT после освобождения ресурсов.
     *
     * Восстанавливает стандартную обработку сигнала для корректного
     * завершения процесса после выполнения отката прикладного сценария.
     */
    void reraise_if_interrupted() noexcept;

  private:
    struct sigaction previous_action_;
};

}