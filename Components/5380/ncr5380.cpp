//
//  ncr5380.cpp
//  Clock Signal
//
//  Created by Thomas Harte on 10/08/2019.
//  Copyright © 2019 Thomas Harte. All rights reserved.
//

#include "ncr5380.hpp"

#include "Outputs/Log.hpp"

namespace {
using Logger = Log::Logger<Log::Source::NCR5380>;
}
// TODO:
//
//	end_of_dma_ should be set if: /EOP && /DACK && (/RD || /WR); for at least 100ns.


using namespace NCR::NCR5380;
using SCSI::Line;

NCR5380::NCR5380(SCSI::Bus &bus, const int clock_rate) :
	bus_(bus),
	clock_rate_(clock_rate) {
	device_id_ = bus_.add_device();
	bus_.add_observer(*this);
}

void NCR5380::write(const int address, const uint8_t value, const bool acknowledge) {
	const auto lock = bus_lock();
	switch(address & 7) {
		case 0:
			Logger::info().append("[0] Set current SCSI bus state to %02x", value);

			state_.data_bus = value;
			if(acknowledge && state_.dma_request && state_.dma_operation == DMAOperation::Send) {
				dma_acknowledge(value);
			}
		break;

		case 1: {
			Logger::info().append("[1] Initiator command register set: %02x", value);
			state_.initiator_command = value;

			state_.bus_output &= ~(Line::Reset | Line::Acknowledge | Line::Busy | Line::SelectTarget | Line::Attention);
			if(value & 0x80) state_.bus_output |= Line::Reset;
			if(value & 0x08) state_.bus_output |= Line::Busy;
			if(value & 0x04) state_.bus_output |= Line::SelectTarget;

			/* bit 5 = differential enable if this were a 5381 */

			state_.test_mode = value & 0x40;
			state_.assert_data_bus = value & 0x01;
			update_control_output();
		} break;

		case 2:
			Logger::info().append("[2] Set mode: %02x", value);
			state_.mode = value;

			// bit 7: 1 = use block mode DMA mode (if DMA mode is also enabled)
			// bit 6: 1 = be a SCSI target; 0 = be an initiator
			// bit 5: 1 = check parity
			// bit 4: 1 = generate an interrupt if parity checking is enabled and an error is found
			// bit 3: 1 = generate an interrupt when an EOP is received from the DMA controller
			// bit 2: 1 = generate an interrupt and reset low 6 bits of register 1 if an unexpected loss of Line::Busy occurs
			// bit 1: 1 = use DMA mode
			// bit 0: 1 = begin arbitration mode (device ID should be in register 0)
			state_.arbitration_in_progress = false;
			state_.phase_mismatch = false;
			switch(state_.mode & 0x3) {
				case 0x0:
					state_.bus_output &= ~SCSI::Line::Busy;
					state_.dma_request = false;
					set_execution_state(ExecutionState::None);
				break;

				case 0x1:
					state_.arbitration_in_progress = true;
					set_execution_state(ExecutionState::WaitingForBusy);
					state_.lost_arbitration = false;
				break;

				default:
					set_execution_state(ExecutionState::PerformingDMA);
					bus_.update_observers();
				break;
			}

			// "[The End of DMA Transfer] bit is reset when the DMA MODE bit
			// is reset (0) in the Mode Register".
			state_.end_of_dma &= bool(value & 0x2);

			update_control_output();
		break;

		case 3:
			Logger::info().append("[3] Set target command: %02x", value);
			state_.target_command = value;
			update_control_output();
		break;

		case 4:
			Logger::info().append("[4] Set select enabled: %02x", value);
		break;

		case 5:
			Logger::info().append("[5] Start DMA send: %02x", value);
			state_.dma_operation = DMAOperation::Send;
		break;

		case 6:
			Logger::info().append("[6] Start DMA target receive: %02x", value);
			state_.dma_operation = DMAOperation::TargetReceive;
		break;

		case 7:
			Logger::info().append("[7] Start DMA initiator receive: %02x", value);
			state_.dma_operation = DMAOperation::InitiatorReceive;
		break;
	}
}

uint8_t NCR5380::read(const int address, const bool acknowledge) {
	const auto lock = bus_lock();
	switch(address & 7) {
		case 0:
			Logger::info().append("[0] Get current SCSI bus state: %02x", (bus_.state() & 0xff));

			if(acknowledge && state_.dma_request && state_.dma_operation == DMAOperation::InitiatorReceive) {
				return dma_acknowledge();
			}
		return uint8_t(bus_.state());

		case 1:
			Logger::info().append(
				"[1] Initiator command register get: %c%c",
				state_.arbitration_in_progress ? 'p' : '-',
				state_.lost_arbitration ? 'l' : '-');
		return
			// Bits repeated as they were set.
			(state_.initiator_command & ~0x60) |

			// Arbitration in progress.
			(state_.arbitration_in_progress ? 0x40 : 0x00) |

			// Lost arbitration.
			(state_.lost_arbitration ? 0x20 : 0x00);

		case 2:
			Logger::info().append("[2] Get mode");
		return state_.mode;

		case 3:
			Logger::info().append("[3] Get target command");
		return state_.target_command;

		case 4: {
			const auto bus_state = bus_.state();
			const uint8_t result =
				((bus_state & Line::Reset)			? 0x80 : 0x00) |
				((bus_state & Line::Busy)			? 0x40 : 0x00) |
				((bus_state & Line::Request)		? 0x20 : 0x00) |
				((bus_state & Line::Message)		? 0x10 : 0x00) |
				((bus_state & Line::Control)		? 0x08 : 0x00) |
				((bus_state & Line::Input)			? 0x04 : 0x00) |
				((bus_state & Line::SelectTarget)	? 0x02 : 0x00) |
				((bus_state & Line::Parity)			? 0x01 : 0x00);
			Logger::info().append("[4] Get current bus state: %02x", result);
			return result;
		}

		case 5: {
			const auto bus_state = bus_.state();
			const uint8_t result =
				(state_.end_of_dma ? 0x80 : 0x00) |
				((state_.dma_request && state_.execution_state == ExecutionState::PerformingDMA) ? 0x40 : 0x00)	|
				/* b5 = parity error */
				(state_.irq ? 0x10 : 0x00) |
				(phase_matches() ? 0x08 : 0x00)	|
				/* b2 = busy error */
				((bus_state & Line::Attention) ? 0x02 : 0x00) |
				((bus_state & Line::Acknowledge) ? 0x01 : 0x00);
			Logger::info().append("[5] Get bus and status: %02x", result);
			return result;
		}

		case 6:
			Logger::info().append("[6] Get input data");
		return 0xff;

		case 7:
			Logger::info().append("[7] Reset parity/interrupt");
			state_.irq = false;
		return 0xff;
	}
	return 0;
}

SCSI::BusState NCR5380::target_output() const {
	SCSI::BusState output = SCSI::DefaultBusState;
	if(state_.target_command & 0x08) output |= Line::Request;
	if(state_.target_command & 0x04) output |= Line::Message;
	if(state_.target_command & 0x02) output |= Line::Control;
	if(state_.target_command & 0x01) output |= Line::Input;
	return output;
}

void NCR5380::update_control_output() {
	const auto lock = bus_lock();

	state_.bus_output &= ~(Line::Request | Line::Message | Line::Control | Line::Input | Line::Acknowledge | Line::Attention);
	if(state_.mode & 0x40) {
		// This is a target; C/D, I/O, /MSG and /REQ are signalled on the bus.
		state_.bus_output |= target_output();
	} else {
		// This is an initiator; /ATN and /ACK are signalled on the bus.
		if(
			(state_.initiator_command & 0x10) ||
			(state_.execution_state == ExecutionState::PerformingDMA && state_.dma_acknowledge)
		) state_.bus_output |= Line::Acknowledge;
		if(state_.initiator_command & 0x02) state_.bus_output |= Line::Attention;
	}
}

void NCR5380::scsi_bus_did_change(SCSI::Bus &, const SCSI::BusState new_state, const double time_since_change) {
	const auto lock = bus_lock();

	/*
		When connected as an Initiator with DMA Mode True,
		if the phase lines I//O, C//D, and /MSG do not match the
		phase bits in the Target Command Register, a phase mismatch
		interrupt is generated when /REQ goes active.
	*/
	if((state_.mode & 0x42) == 0x02 && new_state & SCSI::Line::Request && !phase_matches()) {
		state_.irq = true;
		state_.phase_mismatch = true;
	}

	switch(state_.execution_state) {
		default: break;

		/*
			Official documentation:

				Arbitration is accomplished using a bus-free filter to continuously monitor BSY.
				If BSY remains inactive for at least 400 nsec then the SCSI bus is considered free
				and arbitration may begin. Arbitration will begin if the bus is free, SEL is inactive
				and the ARBITRATION bit (port 2, bit 0) is active. Once arbitration has begun
				(BSY asserted), an arbitration delay of 2.2 /Lsec must elapse before the data bus
				can be examined to deter- mine if arbitration has been won. This delay must be
				implemented in the controlling software driver.

			Personal notes:

				I'm discounting that "arbitratation is accomplished" opening, and assuming that what needs
				to happen is:

					(i) wait for BSY to be inactive;
					(ii) count 400 nsec;
					(iii) check that BSY and SEL are inactive.
		*/

		case ExecutionState::WaitingForBusy:
			if(!(new_state & SCSI::Line::Busy) || time_since_change < SCSI::DeskewDelay) return;
			state_.execution_state = ExecutionState::WatchingBusy;
			[[fallthrough]];

		case ExecutionState::WatchingBusy:
			if(!(new_state & SCSI::Line::Busy)) {
				state_.lost_arbitration = true;
				set_execution_state(ExecutionState::None);
			}

			// Check for having hit 400ns (more or less) since BSY was inactive.
			if(time_since_change >= SCSI::BusSettleDelay) {
//				arbitration_in_progress_ = false;
				if(new_state & SCSI::Line::SelectTarget) {
					state_.lost_arbitration = true;
					set_execution_state(ExecutionState::None);
				} else {
					state_.bus_output &= ~SCSI::Line::Busy;
					set_execution_state(ExecutionState::None);
				}
			}

			/* TODO: there's a bug here, given that the dropping of Busy isn't communicated onward. */
		break;

		case ExecutionState::PerformingDMA:
			if(time_since_change < SCSI::DeskewDelay) return;

			// Signal a DMA request if the request line is active, i.e. meaningful data is
			// on the bus, and this device hasn't yet acknowledged it.
			switch(new_state & (SCSI::Line::Request | SCSI::Line::Acknowledge)) {
				case 0:
					state_.dma_request = false;
				break;
				case SCSI::Line::Request:
					// Don't issue a new DMA request if a phase mismatch has
					// been detected.
					state_.dma_request = !state_.phase_mismatch;
				break;
				case SCSI::Line::Request | SCSI::Line::Acknowledge:
					state_.dma_request = false;
				break;
				case SCSI::Line::Acknowledge:
					state_.dma_acknowledge = false;
					state_.dma_request = false;
					update_control_output();
				break;
			}
		break;
	}
}

void NCR5380::set_execution_state(const ExecutionState state) {
	state_.execution_state = state;
	if(state != ExecutionState::PerformingDMA) {
		state_.dma_operation = DMAOperation::Ready;
	}
}

size_t NCR5380::scsi_id() {
	return device_id_;
}

bool NCR5380::dma_request() {
	return state_.dma_request;
}

uint8_t NCR5380::dma_acknowledge() {
	const auto lock = bus_lock();

	const uint8_t bus_state = uint8_t(bus_.state());

	state_.dma_acknowledge = true;
	state_.dma_request = false;
	update_control_output();

	return bus_state;
}

void NCR5380::reset() {
	const auto lock = bus_lock();
	state_ = State();
}

void NCR5380::dma_acknowledge(const uint8_t value) {
	const auto lock = bus_lock();

	state_.data_bus = value;

	state_.dma_acknowledge = true;
	state_.dma_request = false;
	update_control_output();
}

bool NCR5380::phase_matches() const {
	const auto bus_state = bus_.state();
	return
		(target_output() & (Line::Message | Line::Control | Line::Input)) ==
		(bus_state & (Line::Message | Line::Control | Line::Input));
}

void NCR5380::update_bus() {
	// Data is output only if the data bus is asserted.
	if(state_.assert_data_bus) {
		state_.bus_output = (state_.bus_output & ~SCSI::Line::Data) | state_.data_bus;
	} else {
		state_.bus_output &= ~SCSI::Line::Data;
	}

	// In test mode, still nothing is output. Otherwise throw out
	// the current value of bus_output_.
	if(state_.test_mode) {
		bus_.set_device_output(device_id_, SCSI::DefaultBusState);
	} else {
		bus_.set_device_output(device_id_, state_.bus_output);
	}
}
