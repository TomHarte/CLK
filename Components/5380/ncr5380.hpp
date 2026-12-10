//
//  ncr5380.hpp
//  Clock Signal
//
//  Created by Thomas Harte on 10/08/2019.
//  Copyright © 2019 Thomas Harte. All rights reserved.
//

#pragma once

#include "Storage/MassStorage/SCSI/SCSI.hpp"
#include <cstdint>

namespace NCR::NCR5380 {

/*!
	Models the NCR 5380, a SCSI interface chip.
*/
class NCR5380 final: public SCSI::Bus::Observer {
public:
	NCR5380(SCSI::Bus &, int clock_rate);

	/*! Writes @c value to @c address. */
	void write(int address, uint8_t value, bool dma_acknowledge = false);

	/*! Reads from @c address. */
	uint8_t read(int address, bool dma_acknowledge = false);

	/*! @returns The SCSI ID assigned to this device. */
	size_t scsi_id();

	/*! @return @c true if DMA request is active; @c false otherwise. */
	bool dma_request();

	/*! Signals DMA acknowledge with a simultaneous read. */
	uint8_t dma_acknowledge();

	/*! Signals DMA acknowledge with a simultaneous write. */
	void dma_acknowledge(uint8_t);

	/*! Deasserts all signals, resets all registers. */
	void reset();

private:
	SCSI::Bus &bus_;

	struct BusLock {
		BusLock(NCR5380 &owner) : owner_(owner) {
			owner_.bus_acquire();
		}
		~BusLock() {
			owner_.bus_release();
		}
	private:
		NCR5380 &owner_;
	};
	friend BusLock;

	BusLock bus_lock() {
		return BusLock(*this);
	}

	int bus_retain_count_ = 0;
	void bus_acquire() {
		++bus_retain_count_;
	}
	void bus_release() {
		--bus_retain_count_;
		if(!bus_retain_count_) {
			update_bus();
		}
	}

	const int clock_rate_;
	size_t device_id_;

	enum class ExecutionState {
		None,
		WaitingForBusy,
		WatchingBusy,
		PerformingDMA,
	};
	enum class DMAOperation {
		Ready,
		Send,
		TargetReceive,
		InitiatorReceive
	};

	struct State {
		SCSI::BusState bus_output = SCSI::DefaultBusState;
		SCSI::BusState expected_phase = SCSI::DefaultBusState;

		uint8_t mode = 0x00;
		uint8_t initiator_command = 0x00;
		uint8_t data_bus = 0x00;
		uint8_t target_command = 0x00;
		bool test_mode = false;
		bool assert_data_bus = false;
		bool dma_request = false;
		bool dma_acknowledge = false;
		bool end_of_dma = false;

		bool irq = false;
		bool phase_mismatch = false;

		ExecutionState execution_state = ExecutionState::None;
		DMAOperation dma_operation = DMAOperation::Ready;
		bool lost_arbitration = false;
		bool arbitration_in_progress = false;
	} state_;

	void set_execution_state(ExecutionState state);

	SCSI::BusState target_output() const;
	void update_control_output();

	void scsi_bus_did_change(SCSI::Bus &, SCSI::BusState, double) final;
	bool phase_matches() const;
	void update_bus();
};

}
