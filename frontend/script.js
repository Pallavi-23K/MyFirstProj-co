document.addEventListener('DOMContentLoaded', function() {
  const loginForm = document.getElementById('loginForm');
  if (loginForm) {
    loginForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/login', {
        method: 'POST',
        body: JSON.stringify({
          username: document.getElementById('username').value,
          password: document.getElementById('password').value
        })
      })
      .then(res => res.json())
      .then(data => {
        if(data.status === 'success') {
          localStorage.setItem('username', document.getElementById('username').value);
          window.location.href = 'book_appointment.html';
        } else {
          document.getElementById('loginMsg').textContent = 'Invalid username or password!';
        }
      });
    });
  }

  const signupForm = document.getElementById('signupForm');
  if (signupForm) {
    signupForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/signup', {
        method: 'POST',
        body: JSON.stringify({
          username: document.getElementById('newusername').value,
          password: document.getElementById('newpassword').value,
          emailid: document.getElementById('emailid').value,
          mobilenumber: document.getElementById('mobilenumber').value
        })
      })
      .then(res => res.json())
      .then(data => {
        if(data.status === 'success') {
          window.location.href = 'login.html';
        } else {
          document.getElementById('signupMsg').textContent = 'Signup failed!';
        }
      });
    });
  }

  // Book Appointment
  const bookForm = document.getElementById('bookForm');
  if (bookForm) {
    bookForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/book_appointment', {
        method: 'POST',
        body: JSON.stringify({
          username: localStorage.getItem('username'),
          department: document.getElementById('department').value,
          doctor: document.getElementById('doctor').value,
          date: document.getElementById('date').value,
          time: document.getElementById('time').value
        })
      })
      .then(res => res.json())
      .then(data => {
        if(data.status === 'success') {
          document.getElementById('bookMsg').textContent = 'Appointment booked!';
          setTimeout(function() {
            window.location.href = 'my_appointments.html';
          }, 1000);
        } else {
          document.getElementById('bookMsg').textContent = 'Booking failed!';
        }
      });
    });
  }

  // View My Appointments
  if (window.location.pathname.endsWith('my_appointments.html')) {
    fetch('/api/my_appointments?username=' + encodeURIComponent(localStorage.getItem('username')))
      .then(res => res.json())
      .then(data => {
        const list = document.getElementById('appointmentsList');
        if (list) {
          list.innerHTML = '';
          data.forEach(app => {
            const li = document.createElement('li');
            li.className = 'list-group-item d-flex justify-content-between align-items-center flex-wrap';
            li.innerHTML = `<span>Dept: ${app.department}, Doctor: ${app.doctor}, Date: <span class='app-date'>${app.date}</span>, Time: <span class='app-time'>${app.time}</span></span>`;
            // Reschedule button
            const rescheduleBtn = document.createElement('button');
            rescheduleBtn.textContent = 'Reschedule';
            rescheduleBtn.className = 'btn btn-reschedule btn-sm';
            rescheduleBtn.setAttribute('data-bs-toggle', 'modal');
            rescheduleBtn.setAttribute('data-bs-target', '#rescheduleModal');
            rescheduleBtn.onclick = function() {
              document.getElementById('old-date').value = app.date;
              document.getElementById('old-time').value = app.time;
              document.getElementById('reschedule-date').value = app.date;
              document.getElementById('reschedule-time').value = app.time;
            };
            // Cancel button
            const cancelBtn = document.createElement('button');
            cancelBtn.textContent = 'Cancel';
            cancelBtn.className = 'btn btn-cancel btn-sm';
            cancelBtn.setAttribute('data-bs-toggle', 'modal');
            cancelBtn.setAttribute('data-bs-target', '#cancelModal');
            cancelBtn.onclick = function() {
              document.getElementById('cancel-date').value = app.date;
              document.getElementById('cancel-time').value = app.time;
            };
            li.appendChild(rescheduleBtn);
            li.appendChild(cancelBtn);
            list.appendChild(li);
          });
        }
      });

    // Reschedule form submit
    const rescheduleForm = document.getElementById('rescheduleForm');
    if (rescheduleForm) {
      rescheduleForm.onsubmit = function(e) {
        e.preventDefault();
        fetch('/api/reschedule_appointment', {
          method: 'POST',
          body: JSON.stringify({
            username: localStorage.getItem('username'),
            old_date: document.getElementById('old-date').value,
            old_time: document.getElementById('old-time').value,
            new_date: document.getElementById('reschedule-date').value,
            new_time: document.getElementById('reschedule-time').value
          })
        })
        .then(res => res.json())
        .then(data => {
          if(data.status === 'success') {
            var modal = bootstrap.Modal.getOrCreateInstance(document.getElementById('rescheduleModal'));
            modal.hide();
            alert('Appointment rescheduled!');
            window.location.reload();
          } else {
            alert('Reschedule failed!');
          }
        });
      };
    }

    // Cancel confirmation
    const confirmCancelBtn = document.getElementById('confirmCancelBtn');
    if (confirmCancelBtn) {
      confirmCancelBtn.onclick = function() {
        fetch('/api/cancel_appointment', {
          method: 'POST',
          body: JSON.stringify({
            username: localStorage.getItem('username'),
            date: document.getElementById('cancel-date').value,
            time: document.getElementById('cancel-time').value
          })
        })
        .then(res => res.json())
        .then(data => {
          var modal = bootstrap.Modal.getOrCreateInstance(document.getElementById('cancelModal'));
          modal.hide();
          if(data.status === 'success') {
            alert('Appointment cancelled!');
            window.location.reload();
          } else {
            alert('Cancel failed!');
          }
        });
      };
    }
  }
});
