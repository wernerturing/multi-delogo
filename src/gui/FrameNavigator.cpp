/*
 * Copyright (C) 2018-2026 Werner Turing <werner.turing@protonmail.com>
 *
 * This file is part of multi-delogo.
 *
 * multi-delogo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * multi-delogo is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with multi-delogo.  If not, see <http://www.gnu.org/licenses/>.
 */
#include <algorithm>

#include <gtkmm.h>
#include <glibmm/i18n.h>
#include <cairomm/surface.h>

#include "common/Exceptions.hpp"
#include "common/FrameProvider.hpp"

#include "FrameNavigator.hpp"
#include "FrameNavigatorUtil.hpp"
#include "FrameView.hpp"
#include "Utils.hpp"

using namespace mdl;


FrameNavigator::FrameNavigator(BaseObjectType* cobject,
                               const Glib::RefPtr<Gtk::Builder>& builder,
                               Gtk::Window& parent_window,
                               const Glib::RefPtr<FrameProvider>& frame_provider)
  : Gtk::Grid(cobject)
  , parent_window_(parent_window)
  , frame_provider_(frame_provider)
  , number_of_frames_(frame_provider->get_number_of_frames())
  , frame_number_(-1)
  , duration_(frame_provider->get_duration())
  , frame_view_(nullptr)
  , prev_frame_view_(nullptr)
  , lbl_prev_frame_(nullptr)
  , txt_frame_number_(nullptr)
  , txt_jump_size_(nullptr)
  , lbl_time_pos_(nullptr)
  , zoom_(1)
  , lbl_zoom_(nullptr)
  , btn_zoom_out_(nullptr)
  , btn_zoom_in_(nullptr)
  , btn_zoom_100_(nullptr)
{
  int width = frame_provider_->get_frame_width();
  int height = frame_provider_->get_frame_height();

  frame_surface_ = Cairo::ImageSurface::create(Cairo::Surface::Format::RGB24,
                                               width, height);
  prev_frame_surface_ = Cairo::ImageSurface::create(Cairo::Surface::Format::RGB24,
                                                    width, height);
  empty_surface_ = Cairo::ImageSurface::create(Cairo::Surface::Format::RGB24, 1, 1);

  frame_view_ = Gtk::Builder::get_widget_derived<FrameView>(builder, "frame_view",
                                                            width, height);
  prev_frame_view_ = Gtk::Builder::get_widget_derived<FrameView>(builder, "prev_frame_view",
                                                                 width, height, false);
  lbl_prev_frame_ = builder->get_widget<Gtk::Label>("lbl_prev_frame");

  Glib::signal_idle().connect([&] {
      set_show_prev_frame(PrevFrame::NO);
      return false;
    });

  configure_navigation_bar(builder);
  configure_zoom_bar(builder);
}


void FrameNavigator::configure_navigation_bar(const Glib::RefPtr<Gtk::Builder>& builder)
{
  Gtk::Button* btn_prev = builder->get_widget<Gtk::Button>("btn_prev");
  btn_prev->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::single_step_frame),
               -1));

  Gtk::Button* btn_next = builder->get_widget<Gtk::Button>("btn_next");
  btn_next->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::single_step_frame),
               1));

  Gtk::Button* btn_prev_jump = builder->get_widget<Gtk::Button>("btn_prev_jump");
  btn_prev_jump->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::jump_step_frame),
               -1));

  Gtk::Button* btn_next_jump = builder->get_widget<Gtk::Button>("btn_next_jump");
  btn_next_jump->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::jump_step_frame),
               1));

  Gtk::Button* btn_prev_bigjump = builder->get_widget<Gtk::Button>("btn_prev_bigjump");
  btn_prev_bigjump->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::bigjump_step_frame),
               -1));

  Gtk::Button* btn_next_bigjump = builder->get_widget<Gtk::Button>("btn_next_bigjump");
  btn_next_bigjump->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::bigjump_step_frame),
               1));

  Gtk::Label* lbl_number_of_frames = builder->get_widget<Gtk::Label>("lbl_number_of_frames");
  lbl_number_of_frames->set_text(Glib::ustring::compose("/ %1", number_of_frames_));

  txt_frame_number_ = Gtk::Builder::get_widget_derived<NumericEntry>(builder, "txt_frame_number");
  txt_frame_number_->signal_activate().connect(
    sigc::mem_fun(*this, &FrameNavigator::on_frame_number_activate));
  controller_focus_ = Gtk::EventControllerFocus::create();
  controller_focus_->signal_leave().connect(
    sigc::mem_fun(*this, &FrameNavigator::on_frame_number_activate));
  txt_frame_number_->add_controller(controller_focus_);

  txt_jump_size_ = Gtk::Builder::get_widget_derived<NumericEntry>(builder, "txt_jump_size");

  lbl_time_pos_ = builder->get_widget<Gtk::Label>("lbl_time_pos");
  Gtk::Label* lbl_time_total = builder->get_widget<Gtk::Label>("lbl_time_total");
  lbl_time_total->set_text(format_time_based_on_total(duration_, duration_));
}


void FrameNavigator::configure_zoom_bar(const Glib::RefPtr<Gtk::Builder>& builder)
{
  Gtk::Button* btn_zoom_fit = builder->get_widget<Gtk::Button>("btn_zoom_fit");
  btn_zoom_fit->signal_clicked().connect(
    sigc::mem_fun(*this, &FrameNavigator::on_zoom_fit));

  btn_zoom_out_ = builder->get_widget<Gtk::Button>("btn_zoom_out");
  btn_zoom_out_->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::on_step_zoom),
               -0.1));

  btn_zoom_in_ = builder->get_widget<Gtk::Button>("btn_zoom_in");
  btn_zoom_in_->signal_clicked().connect(
    sigc::bind(sigc::mem_fun(*this, &FrameNavigator::on_step_zoom),
               0.1));

  btn_zoom_100_ = builder->get_widget<Gtk::Button>("btn_zoom_100");
  btn_zoom_100_->signal_clicked().connect(
    sigc::mem_fun(*this, &FrameNavigator::on_zoom_100));

  lbl_zoom_ = builder->get_widget<Gtk::Label>("lbl_zoom");
}


int FrameNavigator::get_number_of_frames() const
{
  return number_of_frames_;
}


int FrameNavigator::get_frame_width() const
{
  return frame_provider_->get_frame_width();
}


int FrameNavigator::get_frame_height() const
{
  return frame_provider_->get_frame_height();
}


double FrameNavigator::get_fps() const
{
  return frame_provider_->get_fps();
}


void FrameNavigator::change_displayed_frame(int new_frame_number)
{
  try {
    new_frame_number = std::clamp(new_frame_number, 1, number_of_frames_);

    if (new_frame_number == frame_number_ + 1) {
      show_next_frame(new_frame_number);
    } else if (new_frame_number == frame_number_ - 1) {
      show_previous_frame(new_frame_number);
    } else if (new_frame_number != frame_number_) {
      show_frame(new_frame_number);
    }

    signal_frame_changed_.emit(new_frame_number);
    frame_number_ = new_frame_number;
    txt_frame_number_->set_value(frame_number_);

    long time_pos = calculate_position((frame_number_ - 1), get_fps());
    lbl_time_pos_->set_label(format_time_based_on_total(time_pos, duration_));
  } catch (const FrameNotAvailableException& e) {
    txt_frame_number_->set_value(frame_number_);
    message_dialog(parent_window_, _("Could not get frame"), Gtk::MessageType::ERROR);
  }
}


void FrameNavigator::show_next_frame(int new_frame_number)
{
  std::swap(frame_surface_, prev_frame_surface_);
  prev_frame_view_->set_image(prev_frame_surface_);

  fetch_and_show_current_frame(new_frame_number);
}


void FrameNavigator::show_previous_frame(int new_frame_number)
{
  std::swap(frame_surface_, prev_frame_surface_);
  frame_view_->set_image(frame_surface_);

  fetch_and_show_prev_frame(new_frame_number);
}


void FrameNavigator::show_frame(int new_frame_number)
{
  fetch_and_show_prev_frame(new_frame_number);
  fetch_and_show_current_frame(new_frame_number);
}


void FrameNavigator::fetch_and_show_current_frame(int new_frame_number)
{
  frame_provider_->get_frame(new_frame_number - 1, frame_surface_);
  frame_view_->set_image(frame_surface_);
}


void FrameNavigator::fetch_and_show_prev_frame(int new_frame_number)
{
  if (new_frame_number != 1) {
    frame_provider_->get_frame(new_frame_number - 2, prev_frame_surface_);
    prev_frame_view_->set_image(prev_frame_surface_);
  } else {
    prev_frame_view_->set_image(empty_surface_);
  }
}


void FrameNavigator::single_step_frame(int direction)
{
  change_displayed_frame(frame_number_ + direction);
}


void FrameNavigator::jump_step_frame(int direction)
{
  change_displayed_frame(frame_number_ + txt_jump_size_->get_value()*direction);
}


void FrameNavigator::bigjump_step_frame(int direction)
{
  jump_step_frame(direction * BIG_JUMP_FACTOR);
}


void FrameNavigator::on_frame_number_activate()
{
  change_displayed_frame(txt_frame_number_->get_value());
}


int FrameNavigator::get_jump_size() const
{
  return txt_jump_size_->get_value();
}


void FrameNavigator::set_jump_size(int jump_size)
{
  txt_jump_size_->set_value(jump_size);
}


void FrameNavigator::set_show_prev_frame(PrevFrame setting)
{
  prev_frame_view_on_size_changed_.disconnect();

  switch (setting) {
  case PrevFrame::NO:
    break;

  case PrevFrame::FIT:
    prev_frame_view_->set_vadjustment(Gtk::Adjustment::create(0, 1, 1));
    prev_frame_view_->set_hadjustment(Gtk::Adjustment::create(0, 1, 1));
    prev_frame_view_on_size_changed_ = prev_frame_view_->signal_size_changed().connect(
      sigc::mem_fun(*this, &FrameNavigator::set_prev_frame_zoom));
    break;

  case PrevFrame::SAME:
    prev_frame_view_->set_vadjustment(frame_view_->get_vadjustment());
    prev_frame_view_->set_hadjustment(frame_view_->get_hadjustment());
    prev_frame_view_->set_zoom(zoom_);
    break;
  }

  lbl_prev_frame_->set_visible(setting != PrevFrame::NO);
  prev_frame_view_->set_visible(setting != PrevFrame::NO);

  prev_frame_setting_ = setting;
}


FrameView* FrameNavigator::get_frame_view()
{
  return frame_view_;
}


FrameNavigator::type_signal_frame_changed FrameNavigator::signal_frame_changed()
{
  return signal_frame_changed_;
}


void FrameNavigator::on_step_zoom(gdouble increment)
{
  set_zoom(std::clamp(zoom_ + increment, 0.1, 1.0));
}


void FrameNavigator::on_zoom_100()
{
  set_zoom(1);
}


void FrameNavigator::on_zoom_fit()
{
  set_zoom(get_zoom_to_fit_ratio(frame_provider_->get_frame_width(), frame_provider_->get_frame_height(),
                                  frame_view_->get_allocated_width(), frame_view_->get_allocated_height()));
}


void FrameNavigator::set_zoom(gdouble zoom)
{
  zoom_ = zoom;

  btn_zoom_out_->set_sensitive(zoom_ > 0.1);
  btn_zoom_in_->set_sensitive(zoom_ < 1.0);
  btn_zoom_100_->set_sensitive(zoom_ != 1.0);

  lbl_zoom_->set_text(Glib::ustring::compose("%1%%", (int) (zoom_ * 100)));

  frame_view_->set_zoom(zoom_);
  if (prev_frame_setting_ == PrevFrame::SAME) {
    prev_frame_view_->set_zoom(zoom_);
  }
}


void FrameNavigator::set_prev_frame_zoom(int width, int height)
{
  gdouble ratio = get_zoom_to_fit_ratio(frame_provider_->get_frame_width(), frame_provider_->get_frame_height(),
                                        width, height);
  prev_frame_view_->set_zoom(ratio);
}
