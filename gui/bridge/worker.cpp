/* gui/bridge/worker.cpp: jobs are events posted to one object living on
** the thread, and Qt delivers posted events to one receiver in the order
** they were posted. gui/bridge/CONTRACT.md */
#include "worker.h"

Worker::Worker()
{
	m_context.moveToThread(&m_thread);
	m_thread.start();
}

Worker::~Worker()
{
	stop();
}

/* from the thread that owns the worker; the job runs on the worker's */
void	Worker::run(std::function<void()> job)
{
	QMetaObject::invokeMethod(&m_context, std::move(job),
		Qt::QueuedConnection);
}

/* lets the running job finish and waits for it; jobs not yet started are
** dropped. Safe to call twice */
void	Worker::stop()
{
	m_thread.quit();
	m_thread.wait();
}
